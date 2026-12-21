#include "infrastructure/image_files.h"

#include "domain/compositor.h"
#include "domain/numeric.h"
#include "domain/picture_limits.h"
#include "infrastructure/psd_reader.h"
#include "infrastructure/psd_writer.h"
#include "infrastructure/tga_reader.h"

#include <QBuffer>
#include <QByteArray>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QSaveFile>
#include <QString>

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

namespace click::infrastructure {

namespace {

using application::ReadFailure;
using application::ReadLoss;
using application::ReadPicture;
using application::SaveFormat;
using application::WriteFailure;
using domain::RgbaImage;
using domain::toSize;

using Failure = std::unexpected<ReadFailure>;

// o JPEG do 1.x sai com essa qualidade
constexpr int jpegQuality = 92;

bool isPsd(std::span<const std::uint8_t> bytes)
{
    constexpr std::array<std::uint8_t, 4> signature {'8', 'B', 'P', 'S'};
    return bytes.size() > signature.size() && std::ranges::equal(bytes.first(4), signature);
}

QByteArray viewOf(std::span<const std::uint8_t> bytes)
{
    // o Qt lê bytes como char
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    const auto *data = reinterpret_cast<const char *>(bytes.data());
    return QByteArray::fromRawData(data, static_cast<qsizetype>(bytes.size()));
}

// A figura pronta; para os formatos sem transparência, sobre branco, como o 1.x.
QImage toQImage(const RgbaImage &pixels, bool overWhite)
{
    QImage image(pixels.width(), pixels.height(),
        overWhite ? QImage::Format_RGB888 : QImage::Format_RGBA8888);
    const auto bytes = pixels.bytes();
    for (int y = 0; y < pixels.height(); ++y) {
        const std::span line(image.scanLine(y), static_cast<std::size_t>(image.bytesPerLine()));
        for (int x = 0; x < pixels.width(); ++x) {
            const std::size_t at = (toSize(y) * toSize(pixels.width()) + toSize(x)) * 4;
            if (!overWhite) {
                std::ranges::copy(bytes.subspan(at, 4), line.subspan(toSize(x) * 4).begin());
                continue;
            }
            const unsigned alpha = bytes[at + 3];
            for (std::size_t channel = 0; channel < 3; ++channel) {
                line[toSize(x) * 3 + channel] =
                    static_cast<uchar>((bytes[at + channel] * alpha + 255 * (255 - alpha)) / 255);
            }
        }
    }
    return image;
}

ReadPicture flatPicture(domain::TiledImage pixels, ReadLoss loss)
{
    const int width = pixels.width();
    const int height = pixels.height();
    std::vector<domain::Layer> layers;
    layers.push_back({.id = 1, .name = {}, .pixels = std::move(pixels)});
    return {.document = domain::Document(width, height, std::move(layers)), .loss = loss};
}

const char *qtFormatName(SaveFormat format)
{
    switch (format) {
    case SaveFormat::Jpeg:
        return "jpeg";
    case SaveFormat::Bmp:
        return "bmp";
    case SaveFormat::Png:
    case SaveFormat::Psd:
        break;
    }
    return "png";
}

} // namespace

std::expected<ReadPicture, ReadFailure> ImageFileReader::readFile(
    const std::filesystem::path &path) const
{
    QFile file(QString::fromStdU16String(path.u16string()));
    if (!file.open(QIODevice::ReadOnly)) {
        return Failure(ReadFailure::CouldNotRead);
    }
    // um arquivo maior que toda a memória que uma figura pode pedir não é lido
    if (std::cmp_greater(file.size(), application::readMemoryLimit)) {
        return Failure(ReadFailure::TooLarge);
    }
    const QByteArray data = file.readAll();
    if (std::cmp_not_equal(data.size(), file.size())) {
        return Failure(ReadFailure::CouldNotRead);
    }
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): os bytes do arquivo
    const auto *bytes = reinterpret_cast<const std::uint8_t *>(data.constData());
    return read(std::span(bytes, static_cast<std::size_t>(data.size())));
}

std::expected<ReadPicture, ReadFailure> ImageFileReader::read(std::span<const std::uint8_t> bytes)
{
    ReadLoss loss = ReadLoss::None;
    const bool psd = isPsd(bytes);
    if (psd) {
        auto layered = readPsd(bytes);
        if (layered.has_value() || layered.error() == ReadFailure::TooLarge) {
            return layered;
        }
        loss = ReadLoss::Flattened;
    }

    QByteArray data = viewOf(bytes);
    QBuffer buffer(&data);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    // a foto tirada com a câmera de lado abre em pé
    reader.setAutoTransform(true);
    // o limite vale para o processo todo; é o mesmo do leitor de PSD
    QImageReader::setAllocationLimit(
        static_cast<int>(application::readMemoryLimit / (std::uint64_t {1024} * 1024)));
    const QSize size = reader.size();
    if (size.width() > domain::maxPictureSide || size.height() > domain::maxPictureSide) {
        return Failure(ReadFailure::TooLarge);
    }
    QImage image = reader.read();
    if (!image.isNull()) {
        if (!domain::isValidPictureSize(image.width(), image.height())) {
            return Failure(ReadFailure::TooLarge);
        }
        // O Qt pode converter no lugar. Cortar desses bytes direto para os
        // tiles evita outra cópia do tamanho da foto inteira.
        image.convertTo(QImage::Format_RGBA8888);
        if (image.isNull() || image.format() != QImage::Format_RGBA8888) {
            return Failure(ReadFailure::TooLarge);
        }
        const std::span pixels(image.constBits(), static_cast<std::size_t>(image.sizeInBytes()));
        return flatPicture(domain::TiledImage::fromRgba(image.width(), image.height(), pixels,
                               static_cast<std::size_t>(image.bytesPerLine())),
            loss);
    }
    if (psd) {
        return Failure(ReadFailure::Unsupported);
    }
    // o TGA não tem assinatura: só depois de nenhum outro formato reconhecer os bytes
    auto tga = readTga(bytes);
    if (!tga.has_value()) {
        return Failure(tga.error());
    }
    return flatPicture(domain::TiledImage::fromImage(*tga), ReadLoss::None);
}

std::expected<std::vector<std::uint8_t>, WriteFailure> ImageFileWriter::write(
    const domain::Document &document, SaveFormat format) const
{
    if (format == SaveFormat::Psd) {
        return writePsd(document);
    }
    const QImage image =
        toQImage(domain::flattened(document), !application::keepsTransparency(format));
    QByteArray data;
    QBuffer buffer(&data);
    buffer.open(QIODevice::WriteOnly);
    QImageWriter writer(&buffer, qtFormatName(format));
    if (format == SaveFormat::Jpeg) {
        writer.setQuality(jpegQuality);
    }
    if (!writer.write(image)) {
        return std::unexpected(WriteFailure::CouldNotEncode);
    }
    return std::vector<std::uint8_t>(data.begin(), data.end());
}

std::expected<void, WriteFailure> ImageFileWriter::writeFile(
    const domain::Document &document, SaveFormat format, const std::filesystem::path &path) const
{
    const auto bytes = write(document, format);
    if (!bytes.has_value()) {
        return std::unexpected(bytes.error());
    }
    // gravar num arquivo ao lado e só trocar no fim: um disco cheio não estraga o que já estava
    QSaveFile file(QString::fromStdU16String(path.u16string()));
    if (!file.open(QIODevice::WriteOnly)) {
        return std::unexpected(WriteFailure::CouldNotWrite);
    }
    const QByteArray data = viewOf(*bytes);
    if (file.write(data) != data.size() || !file.commit()) {
        return std::unexpected(WriteFailure::CouldNotWrite);
    }
    return {};
}

} // namespace click::infrastructure
