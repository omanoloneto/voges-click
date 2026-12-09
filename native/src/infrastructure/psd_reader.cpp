#include "infrastructure/psd_reader.h"

#include "domain/numeric.h"
#include "domain/picture_limits.h"
#include "infrastructure/byte_reader.h"
#include "infrastructure/packbits.h"
#include "infrastructure/psd_format.h"

#include <QString>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include <zlib.h>

namespace click::infrastructure {

namespace {

using application::ReadFailure;
using application::ReadLoss;
using application::ReadPicture;
using domain::RgbaImage;
using domain::TiledImage;
using domain::toSize;

using Bytes = std::span<const std::uint8_t>;
using Failure = std::unexpected<ReadFailure>;
// Os canais de uma camada, do alfa (0) ao azul (3).
using Planes = std::array<std::optional<std::vector<std::uint8_t>>, 4>;

constexpr std::uint16_t grayscaleMode = 1;
constexpr std::uint16_t rgbMode = 3;
// o CMYK só abre achatado, como no 1.x
constexpr std::uint16_t cmykMode = 4;
constexpr std::uint16_t maxChannels = 56;
constexpr int maxLayers = 8'000;
// camada a mais que isso da figura não faz sentido e estouraria as contas em int
constexpr std::int64_t maxLayerReach = std::int64_t {10} * domain::maxPictureSide;

constexpr std::array<std::string_view, 20> adjustmentKeys {
    "SoCo",
    "GdFl",
    "PtFl",
    "brit",
    "levl",
    "curv",
    "expA",
    "vibA",
    "hue ",
    "hue2",
    "blnc",
    "blwh",
    "phfl",
    "mixr",
    "clrL",
    "nvrt",
    "post",
    "thrs",
    "grdm",
    "selc",
};

// O que não sobrevive aqui: texto editável, efeitos, objetos inteligentes, máscaras vetoriais.
constexpr std::array<std::string_view, 8> lossyKeys {
    "TySh",
    "lfx2",
    "lrFX",
    "SoLd",
    "PlLd",
    "SoLE",
    "vmsk",
    "vsms",
};

bool contains(std::span<const std::string_view> keys, std::string_view key)
{
    return std::ranges::find(keys, key) != keys.end();
}

std::string_view textOf(Bytes bytes)
{
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): os bytes já são o texto
    return {reinterpret_cast<const char *>(bytes.data()), bytes.size()};
}

std::string latin1Name(Bytes bytes)
{
    return QString::fromLatin1(textOf(bytes)).toStdString();
}

std::string utf16Name(Bytes bytes)
{
    std::u16string units;
    units.reserve(bytes.size() / 2);
    for (std::size_t at = 0; at + 1 < bytes.size(); at += 2) {
        units.push_back(
            static_cast<char16_t>((unsigned {bytes[at]} << 8U) | unsigned {bytes[at + 1]}));
    }
    while (!units.empty() && units.back() == 0) {
        units.pop_back();
    }
    return QString::fromUtf16(units.data(), static_cast<qsizetype>(units.size())).toStdString();
}

// O canal todo de uma vez, sem sair de target: um canal que promete mais do
// que a camada guarda para no tamanho dela.
bool inflateInto(Bytes compressed, std::span<std::uint8_t> target)
{
    if (compressed.size() > std::numeric_limits<uInt>::max()
        || target.size() > std::numeric_limits<uInt>::max()) {
        return false;
    }
    z_stream stream {};
    if (inflateInit(&stream) != Z_OK) {
        return false;
    }
    stream.next_in = compressed.data();
    stream.avail_in = static_cast<uInt>(compressed.size());
    stream.next_out = target.data();
    stream.avail_out = static_cast<uInt>(target.size());
    const int result = inflate(&stream, Z_FINISH);
    const bool full = stream.avail_out == 0;
    inflateEnd(&stream);
    return full && (result == Z_STREAM_END || result == Z_OK || result == Z_BUF_ERROR);
}

struct Header {
    int width = 0;
    int height = 0;
    int depth = 0;
    std::uint16_t mode = 0;
    std::uint16_t channels = 0;
};

struct Channel {
    int id = 0;
    std::uint32_t length = 0;
};

// Uma camada como o arquivo a descreve, antes de virar Layer.
struct Record {
    std::int64_t top = 0;
    std::int64_t left = 0;
    std::int64_t bottom = 0;
    std::int64_t right = 0;
    std::vector<Channel> channels;
    std::string blendKey;
    std::uint8_t opacity = 255;
    bool visible = true;
    std::string name;
    // 1 e 2 abrem um grupo, 3 fecha
    std::uint32_t section = 0;
    bool adjustment = false;
    std::optional<TiledImage> pixels;

    [[nodiscard]] std::int64_t width() const noexcept { return right - left; }
    [[nodiscard]] std::int64_t height() const noexcept { return bottom - top; }
};

class Reader {
public:
    Reader(ByteReader &input, const Header &header, std::uint64_t memoryLimit)
        : m_input(input)
        , m_header(header)
        , m_budget(memoryLimit)
    {
    }

    [[nodiscard]] bool simplified() const noexcept { return m_simplified; }
    [[nodiscard]] bool hasRecords() const noexcept { return !m_records.empty(); }

    [[nodiscard]] std::expected<void, ReadFailure> readLayers()
    {
        const int count = std::abs(int {m_input.i16()});
        if (count > maxLayers) {
            return Failure(ReadFailure::TooLarge);
        }
        for (int i = 0; i < count; ++i) {
            auto record = readRecord();
            if (!record.has_value()) {
                return Failure(record.error());
            }
            m_records.push_back(std::move(*record));
        }
        for (Record &record : m_records) {
            if (const auto read = readPixels(record); !read.has_value()) {
                return read;
            }
        }
        return {};
    }

    // As camadas com pixels, a de baixo primeiro. Um grupo vira as suas
    // camadas, escondidas quando ele está.
    [[nodiscard]] std::vector<domain::Layer> layers() const
    {
        std::vector<domain::Layer> found;
        std::vector<bool> groups;
        for (const Record &record : m_records | std::views::reverse) {
            if (record.section == 1 || record.section == 2) {
                groups.push_back(record.visible);
                continue;
            }
            if (record.section == 3) {
                if (!groups.empty()) {
                    groups.pop_back();
                }
                continue;
            }
            if (!record.pixels.has_value() && record.adjustment) {
                continue;
            }
            found.push_back({.name = record.name,
                .pixels = record.pixels.value_or(TiledImage::transparent(1, 1)),
                .offsetX = static_cast<int>(record.left),
                .offsetY = static_cast<int>(record.top),
                .visible = record.visible && !std::ranges::contains(groups, false),
                .opacity = record.opacity / 255.0,
                .blend = blendModeOfPsdKey(record.blendKey)});
        }
        std::ranges::reverse(found);
        for (std::size_t index = 0; index < found.size(); ++index) {
            found[index].id = domain::toInt(index) + 1;
        }
        return found;
    }

    // A figura pronta que todo PSD carrega, para arquivos sem camadas. Um
    // quarto canal ali é uma seleção guardada, não transparência.
    [[nodiscard]] std::expected<RgbaImage, ReadFailure> readMerged()
    {
        const bool cmyk = m_header.mode == cmykMode;
        const std::size_t colors = colorChannels();
        if (m_header.channels < colors) {
            return Failure(ReadFailure::NotAPicture);
        }
        // no RGB e no cinza o canal a mais é uma seleção guardada; no CMYK, como
        // o 1.x a lia pelo pacote image, é transparência
        const std::size_t wanted = cmyk && m_header.channels > colors ? colors + 1 : colors;
        if (const auto spent = spend(m_header.width, m_header.height); !spent.has_value()) {
            return Failure(spent.error());
        }
        auto planes = readMergedPlanes(wanted);
        if (!planes.has_value()) {
            return Failure(planes.error());
        }
        if (cmyk) {
            return fromCmyk(*planes, m_header.width, m_header.height);
        }
        Planes colorsOnly;
        for (std::size_t channel = 0; channel < colors; ++channel) {
            colorsOnly.at(channel + 1) = std::move(planes->at(channel));
        }
        return assemble(std::move(colorsOnly), m_header.width, m_header.height);
    }

private:
    [[nodiscard]] std::size_t sampleBytes() const noexcept { return toSize(m_header.depth / 8); }

    [[nodiscard]] std::size_t colorChannels() const noexcept
    {
        switch (m_header.mode) {
        case grayscaleMode:
            return 1;
        case cmykMode:
            return 4;
        default:
            return 3;
        }
    }

    // Os primeiros count canais da figura pronta, em amostras de 8 bits.
    [[nodiscard]] std::expected<std::vector<std::vector<std::uint8_t>>, ReadFailure>
    readMergedPlanes(std::size_t count)
    {
        const std::size_t rowBytes = toSize(m_header.width) * sampleBytes();
        const std::size_t height = toSize(m_header.height);
        std::vector<std::vector<std::uint8_t>> planes;
        switch (m_input.u16()) {
        case 0:
            for (std::size_t channel = 0; channel < count; ++channel) {
                const Bytes raw = m_input.take(rowBytes * height);
                if (m_input.failed()) {
                    return Failure(ReadFailure::NotAPicture);
                }
                planes.push_back(toBytes(raw));
            }
            return planes;
        case 1: {
            const std::size_t rows = m_header.channels * height;
            if (!m_input.has(rows * 2)) {
                return Failure(ReadFailure::NotAPicture);
            }
            std::vector<std::uint16_t> lengths(rows);
            std::ranges::generate(lengths, [this] { return m_input.u16(); });
            for (std::size_t channel = 0; channel < count; ++channel) {
                planes.push_back(toBytes(
                    unpackRows(std::span(lengths).subspan(channel * height, height), rowBytes)));
                if (m_input.failed()) {
                    return Failure(ReadFailure::NotAPicture);
                }
            }
            return planes;
        }
        default:
            return Failure(ReadFailure::Unsupported);
        }
    }

    // A conta do pacote image, que o 1.x usava: o PSD guarda a tinta invertida
    // (255 é sem tinta), e o preto escurece as três cores.
    [[nodiscard]] static RgbaImage fromCmyk(
        const std::vector<std::vector<std::uint8_t>> &planes, int width, int height)
    {
        RgbaImage image(width, height);
        const auto bytes = image.bytes();
        const auto mixed = [](std::uint8_t stored, std::uint8_t black) {
            const double ink = (255 - stored) / 255.0;
            const double darkness = (255 - black) / 255.0;
            return static_cast<std::uint8_t>(std::lround(255.0 * (1.0 - ink) * (1.0 - darkness)));
        };
        for (std::size_t at = 0; at < bytes.size() / domain::bytesPerPixel; ++at) {
            const std::size_t pixel = at * domain::bytesPerPixel;
            const std::uint8_t black = planes[3][at];
            bytes[pixel] = mixed(planes[0][at], black);
            bytes[pixel + 1] = mixed(planes[1][at], black);
            bytes[pixel + 2] = mixed(planes[2][at], black);
            bytes[pixel + 3] = planes.size() > 4 ? planes[4][at] : 255;
        }
        return image;
    }

    // Reserva a memória de uma camada de width × height, ou diz que o arquivo
    // pede demais. Ler uma camada usa o dobro disso por um instante: os canais
    // e a imagem montada.
    [[nodiscard]] std::expected<void, ReadFailure> spend(std::int64_t width, std::int64_t height)
    {
        if (width > domain::maxPictureSide || height > domain::maxPictureSide) {
            return Failure(ReadFailure::TooLarge);
        }
        const auto bytes = static_cast<std::uint64_t>(
            domain::pictureBytes(static_cast<int>(width), static_cast<int>(height)));
        if (bytes * 2 > m_budget) {
            return Failure(ReadFailure::TooLarge);
        }
        m_budget -= bytes;
        return {};
    }

    [[nodiscard]] std::expected<Record, ReadFailure> readRecord()
    {
        Record record;
        record.top = m_input.i32();
        record.left = m_input.i32();
        record.bottom = m_input.i32();
        record.right = m_input.i32();
        const std::uint16_t channelCount = m_input.u16();
        if (channelCount > maxChannels) {
            return Failure(ReadFailure::NotAPicture);
        }
        for (std::uint16_t i = 0; i < channelCount; ++i) {
            const int id = m_input.i16();
            record.channels.push_back({.id = id, .length = m_input.u32()});
        }
        if (textOf(m_input.take(4)) != "8BIM") {
            return Failure(ReadFailure::NotAPicture);
        }
        record.blendKey = textOf(m_input.take(4));
        record.opacity = m_input.u8();
        // recorte: a camada só aparece por cima da de baixo, o que aqui não existe
        if (m_input.u8() != 0) {
            m_simplified = true;
        }
        record.visible = (m_input.u8() & 2U) == 0;
        m_input.skip(1);

        const std::uint32_t extraLength = m_input.u32();
        if (!m_input.has(extraLength)) {
            return Failure(ReadFailure::NotAPicture);
        }
        const std::size_t extraEnd = m_input.position() + extraLength;
        const std::uint32_t maskLength = m_input.u32();
        if (maskLength > 0) {
            m_simplified = true;
        }
        m_input.skip(maskLength);
        m_input.skip(m_input.u32());
        const std::uint8_t nameLength = m_input.u8();
        record.name = latin1Name(m_input.take(nameLength));
        m_input.skip(3U - nameLength % 4U);
        readExtraBlocks(record, extraEnd);
        m_input.seek(extraEnd);

        if (m_input.failed()) {
            return Failure(ReadFailure::NotAPicture);
        }
        const auto reach = [](std::int64_t value) { return std::abs(value) <= maxLayerReach; };
        if (!reach(record.top) || !reach(record.left) || !reach(record.bottom)
            || !reach(record.right)) {
            return Failure(ReadFailure::NotAPicture);
        }
        return record;
    }

    void readExtraBlocks(Record &record, std::size_t extraEnd)
    {
        while (!m_input.failed() && m_input.position() <= extraEnd
            && extraEnd - m_input.position() >= 12) {
            const std::string_view signature = textOf(m_input.take(4));
            if (signature != "8BIM" && signature != "8B64") {
                return;
            }
            const std::string_view key = textOf(m_input.take(4));
            const std::uint32_t length = m_input.u32();
            const std::uint64_t next = m_input.position() + ((std::uint64_t {length} + 1) & ~1ULL);
            if (m_input.failed() || next > extraEnd) {
                return;
            }
            if (key == "luni" && length >= 4) {
                const std::uint32_t units = m_input.u32();
                if (std::uint64_t {units} * 2 <= length - 4) {
                    record.name = utf16Name(m_input.take(std::size_t {units} * 2));
                }
            } else if ((key == "lsct" || key == "lsdk") && length >= 4) {
                record.section = m_input.u32();
                m_simplified = true;
            } else if (contains(adjustmentKeys, key)) {
                record.adjustment = true;
                m_simplified = true;
            } else if (contains(lossyKeys, key)) {
                m_simplified = true;
            }
            m_input.seek(static_cast<std::size_t>(next));
        }
    }

    [[nodiscard]] std::expected<void, ReadFailure> readPixels(Record &record)
    {
        const std::int64_t width = record.width();
        const std::int64_t height = record.height();
        const bool sound = width > 0 && height > 0 && record.section == 0;
        if (sound) {
            if (const auto spent = spend(width, height); !spent.has_value()) {
                return spent;
            }
        }
        Planes planes;
        for (const Channel &channel : record.channels) {
            if (!m_input.has(channel.length)) {
                return Failure(ReadFailure::NotAPicture);
            }
            const std::size_t end = m_input.position() + channel.length;
            if (sound && channel.id >= -1 && channel.id <= 2 && channel.length >= 2) {
                auto plane = readPlane(static_cast<int>(width), static_cast<int>(height), end);
                if (!plane.has_value()) {
                    return Failure(plane.error());
                }
                planes.at(toSize(channel.id + 1)) = std::move(*plane);
            }
            m_input.seek(end);
        }
        if (sound) {
            const RgbaImage image =
                assemble(std::move(planes), static_cast<int>(width), static_cast<int>(height));
            record.pixels = TiledImage::fromImage(image);
        }
        return {};
    }

    // Um canal em amostras de 8 bits, seja qual for a profundidade do arquivo.
    [[nodiscard]] std::expected<std::vector<std::uint8_t>, ReadFailure> readPlane(
        int width, int height, std::size_t end)
    {
        const std::size_t rowBytes = toSize(width) * sampleBytes();
        const std::size_t total = rowBytes * toSize(height);
        const std::uint16_t compression = m_input.u16();
        std::vector<std::uint8_t> raw;
        switch (compression) {
        case 0: {
            const Bytes bytes = m_input.take(total);
            raw.assign(bytes.begin(), bytes.end());
            break;
        }
        case 1: {
            if (!m_input.has(toSize(height) * 2)) {
                return Failure(ReadFailure::NotAPicture);
            }
            std::vector<std::uint16_t> lengths(toSize(height));
            std::ranges::generate(lengths, [this] { return m_input.u16(); });
            raw = unpackRows(lengths, rowBytes);
            break;
        }
        case 2:
        case 3: {
            if (m_input.position() > end) {
                return Failure(ReadFailure::NotAPicture);
            }
            raw.resize(total);
            if (!inflateInto(m_input.take(end - m_input.position()), raw)) {
                return Failure(ReadFailure::NotAPicture);
            }
            if (compression == 3) {
                undoPrediction(raw, toSize(width), toSize(height));
            }
            break;
        }
        default:
            return Failure(ReadFailure::Unsupported);
        }
        if (m_input.failed()) {
            return Failure(ReadFailure::NotAPicture);
        }
        return toBytes(raw);
    }

    [[nodiscard]] std::vector<std::uint8_t> unpackRows(
        std::span<const std::uint16_t> lengths, std::size_t rowBytes)
    {
        std::vector<std::uint8_t> plane(rowBytes * lengths.size());
        for (std::size_t row = 0; row < lengths.size(); ++row) {
            const Bytes packed = m_input.take(lengths[row]);
            if (m_input.failed()) {
                break;
            }
            unpackBits(packed, std::span(plane).subspan(row * rowBytes, rowBytes));
        }
        return plane;
    }

    // O ZIP com previsão guarda cada amostra como a diferença para a da esquerda.
    void undoPrediction(std::span<std::uint8_t> data, std::size_t width, std::size_t height) const
    {
        if (m_header.depth == 8) {
            for (std::size_t row = 0; row < height; ++row) {
                const std::size_t start = row * width;
                for (std::size_t at = start + 1; at < start + width; ++at) {
                    data[at] = static_cast<std::uint8_t>(data[at] + data[at - 1]);
                }
            }
            return;
        }
        for (std::size_t row = 0; row < height; ++row) {
            const std::size_t start = row * width * 2;
            for (std::size_t at = start + 2; at < start + width * 2; at += 2) {
                const auto sampleAt = [&data](std::size_t index) {
                    return (unsigned {data[index]} << 8U) | unsigned {data[index + 1]};
                };
                const auto value = static_cast<std::uint16_t>(sampleAt(at) + sampleAt(at - 2));
                data[at] = static_cast<std::uint8_t>(value >> 8U);
                data[at + 1] = static_cast<std::uint8_t>(value & 0xFFU);
            }
        }
    }

    // De 16 bits fica o byte mais alto de cada amostra.
    [[nodiscard]] std::vector<std::uint8_t> toBytes(Bytes samples) const
    {
        if (m_header.depth == 8) {
            return {samples.begin(), samples.end()};
        }
        std::vector<std::uint8_t> bytes(samples.size() / 2);
        for (std::size_t at = 0; at < bytes.size(); ++at) {
            bytes[at] = samples[at * 2];
        }
        return bytes;
    }

    // Canal que falta é preto, alfa que falta é opaco. Os canais são soltos
    // aqui, antes de a imagem virar tiles.
    [[nodiscard]] RgbaImage assemble(Planes planes, int width, int height) const
    {
        RgbaImage image(width, height);
        const auto &alpha = planes[0];
        const auto &red = planes[1];
        const bool gray = m_header.mode == grayscaleMode;
        const auto &green = gray ? red : planes[2];
        const auto &blue = gray ? red : planes[3];
        const auto sample = [](const std::optional<std::vector<std::uint8_t>> &plane,
                                std::size_t at, std::uint8_t missing) {
            return plane.has_value() && at < plane->size() ? (*plane)[at] : missing;
        };
        const auto bytes = image.bytes();
        for (std::size_t at = 0; at < bytes.size() / domain::bytesPerPixel; ++at) {
            const std::size_t pixel = at * domain::bytesPerPixel;
            bytes[pixel] = sample(red, at, 0);
            bytes[pixel + 1] = sample(green, at, 0);
            bytes[pixel + 2] = sample(blue, at, 0);
            bytes[pixel + 3] = sample(alpha, at, 255);
        }
        return image;
    }

    ByteReader &m_input;
    Header m_header;
    std::vector<Record> m_records;
    bool m_simplified = false;
    std::uint64_t m_budget;
};

ReadLoss lossOfMerged(bool flattened, bool simplified)
{
    if (flattened) {
        return ReadLoss::Flattened;
    }
    return simplified ? ReadLoss::Simplified : ReadLoss::None;
}

std::expected<Header, ReadFailure> readHeader(ByteReader &input)
{
    if (textOf(input.take(4)) != "8BPS") {
        return Failure(ReadFailure::NotAPicture);
    }
    const std::uint16_t version = input.u16();
    if (version == 2) {
        return Failure(ReadFailure::Unsupported);
    }
    if (version != 1) {
        return Failure(ReadFailure::NotAPicture);
    }
    input.skip(6);
    Header header;
    header.channels = input.u16();
    const std::uint32_t height = input.u32();
    const std::uint32_t width = input.u32();
    header.depth = input.u16();
    header.mode = input.u16();
    if (input.failed() || width < 1 || height < 1) {
        return Failure(ReadFailure::NotAPicture);
    }
    if (width > domain::maxPictureSide || height > domain::maxPictureSide) {
        return Failure(ReadFailure::TooLarge);
    }
    if ((header.depth != 8 && header.depth != 16)
        || (header.mode != rgbMode && header.mode != grayscaleMode && header.mode != cmykMode)) {
        return Failure(ReadFailure::Unsupported);
    }
    header.width = static_cast<int>(width);
    header.height = static_cast<int>(height);
    return header;
}

// Os arquivos de 16 bits guardam as camadas num bloco depois do lugar de sempre.
std::expected<void, ReadFailure> readLayerBlocks(
    ByteReader &input, Reader &reader, std::size_t sectionEnd)
{
    while (!reader.hasRecords() && !input.failed() && input.position() <= sectionEnd
        && sectionEnd - input.position() >= 12) {
        const std::string_view signature = textOf(input.take(4));
        if (signature != "8BIM" && signature != "8B64") {
            break;
        }
        const std::string_view key = textOf(input.take(4));
        const std::uint32_t length = input.u32();
        if (!input.has(length)) {
            return Failure(ReadFailure::NotAPicture);
        }
        if (key == "Lr16") {
            return reader.readLayers();
        }
        if (key == "Lr32") {
            return Failure(ReadFailure::Unsupported);
        }
        const std::uint64_t next = input.position() + ((std::uint64_t {length} + 3) & ~3ULL);
        if (next > sectionEnd) {
            break;
        }
        input.seek(static_cast<std::size_t>(next));
    }
    return {};
}

} // namespace

std::expected<ReadPicture, ReadFailure> readPsd(
    std::span<const std::uint8_t> bytes, std::uint64_t memoryLimit)
{
    ByteReader input(bytes);
    const auto header = readHeader(input);
    if (!header.has_value()) {
        return Failure(header.error());
    }
    Reader reader(input, *header, memoryLimit);

    input.skip(input.u32());
    input.skip(input.u32());
    const std::uint32_t sectionLength = input.u32();
    if (!input.has(sectionLength)) {
        return Failure(ReadFailure::NotAPicture);
    }
    const std::size_t sectionEnd = input.position() + sectionLength;
    // as camadas de um CMYK não são lidas: ele abre só com a figura pronta
    const bool flattened = header->mode == cmykMode;
    if (sectionLength > 0 && !flattened) {
        const std::uint32_t infoLength = input.u32();
        if (!input.has(infoLength)) {
            return Failure(ReadFailure::NotAPicture);
        }
        const std::size_t infoEnd = input.position() + infoLength;
        if (infoLength > 0) {
            if (const auto read = reader.readLayers(); !read.has_value()) {
                return Failure(read.error());
            }
        }
        input.seek(infoEnd);
        if (input.position() > sectionEnd) {
            return Failure(ReadFailure::NotAPicture);
        }
        if (sectionEnd - input.position() >= 4) {
            input.skip(input.u32());
        }
        if (const auto read = readLayerBlocks(input, reader, sectionEnd); !read.has_value()) {
            return Failure(read.error());
        }
        if (input.failed()) {
            return Failure(ReadFailure::NotAPicture);
        }
    }

    const bool lossy = reader.simplified() || header->depth != 8;
    auto layers = reader.layers();
    if (!layers.empty()) {
        return ReadPicture {
            .document = domain::Document(header->width, header->height, std::move(layers)),
            .loss = lossy ? ReadLoss::Simplified : ReadLoss::None};
    }

    input.seek(sectionEnd);
    auto merged = reader.readMerged();
    if (!merged.has_value()) {
        return Failure(merged.error());
    }
    std::vector<domain::Layer> flat;
    flat.push_back({.id = 1, .name = {}, .pixels = TiledImage::fromImage(*merged)});
    return ReadPicture {
        .document = domain::Document(header->width, header->height, std::move(flat)),
        .loss = lossOfMerged(flattened, lossy || reader.hasRecords())};
}

} // namespace click::infrastructure
