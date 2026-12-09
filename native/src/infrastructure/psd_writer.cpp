#include "infrastructure/psd_writer.h"

#include "domain/compositor.h"
#include "domain/numeric.h"
#include "domain/picture_limits.h"
#include "infrastructure/packbits.h"
#include "infrastructure/psd_format.h"

#include <QString>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>

namespace click::infrastructure {

namespace {

using domain::PixelRect;
using domain::RgbaImage;
using domain::toSize;

constexpr std::size_t alphaChannel = 3;
// a ordem dos canais de cada camada: o alfa primeiro, como o Photoshop
constexpr std::array<std::size_t, 4> layerChannels {alphaChannel, 0, 1, 2};
constexpr std::size_t longestPascalName = 255;

// Escreve números big endian.
class Output {
public:
    [[nodiscard]] std::size_t size() const noexcept { return m_bytes.size(); }
    [[nodiscard]] std::vector<std::uint8_t> take() { return std::move(m_bytes); }

    void add(std::span<const std::uint8_t> bytes)
    {
        m_bytes.insert(m_bytes.end(), bytes.begin(), bytes.end());
    }
    void zeros(std::size_t count) { m_bytes.insert(m_bytes.end(), count, 0); }
    void u8(unsigned value) { m_bytes.push_back(static_cast<std::uint8_t>(value & 0xFFU)); }
    void u16(unsigned value)
    {
        u8(value >> 8U);
        u8(value);
    }
    void i16(int value) { u16(static_cast<unsigned>(value) & 0xFFFFU); }
    void u32(std::uint32_t value)
    {
        u16(value >> 16U);
        u16(value & 0xFFFFU);
    }
    void i32(int value) { u32(static_cast<std::uint32_t>(value)); }
    void ascii(std::string_view text)
    {
        for (const char letter : text) {
            u8(static_cast<unsigned char>(letter));
        }
    }

    // O nome antigo de um byte por letra que toda camada ainda precisa; o de verdade vai no bloco
    // luni.
    void pascal(const QString &name)
    {
        const qsizetype length = std::min<qsizetype>(name.size(), longestPascalName);
        u8(static_cast<unsigned>(length));
        for (qsizetype at = 0; at < length; ++at) {
            const char16_t unit = name[at].unicode();
            u8(unit < 128 ? unit : u'?');
        }
        zeros(3 - toSize(static_cast<int>(length)) % 4);
    }

    void unicode(const QString &name)
    {
        const auto units = toSize(static_cast<int>(name.size()));
        const std::size_t padding = (4 - (4 + units * 2) % 4) % 4;
        u32(static_cast<std::uint32_t>(4 + units * 2 + padding));
        u32(static_cast<std::uint32_t>(units));
        for (const QChar unit : name) {
            u16(unit.unicode());
        }
        zeros(padding);
    }

private:
    std::vector<std::uint8_t> m_bytes;
};

// As linhas empacotadas de um canal: o tipo de compressão, o tamanho de cada linha e as linhas.
void addPackedRows(Output &out, const std::vector<std::vector<std::uint8_t>> &rows)
{
    for (const auto &row : rows) {
        out.u16(static_cast<unsigned>(row.size()));
    }
    for (const auto &row : rows) {
        out.add(row);
    }
}

std::vector<std::uint8_t> packedPlane(const RgbaImage *image, std::size_t channel)
{
    Output out;
    out.u16(1);
    if (image == nullptr) {
        return out.take();
    }
    std::vector<std::vector<std::uint8_t>> rows;
    std::vector<std::uint8_t> row(toSize(image->width()));
    const auto bytes = image->bytes();
    for (int y = 0; y < image->height(); ++y) {
        const std::size_t start = toSize(y) * toSize(image->width()) * domain::bytesPerPixel;
        for (std::size_t x = 0; x < row.size(); ++x) {
            row[x] = bytes[start + x * domain::bytesPerPixel + channel];
        }
        rows.push_back(packBits(row));
    }
    addPackedRows(out, rows);
    return out.take();
}

// O Photoshop guarda a figura pronta sobre branco, com a transparência num quarto canal.
void addMerged(Output &out, const RgbaImage &merged, bool transparent)
{
    const std::size_t channels = transparent ? 4 : 3;
    const auto bytes = merged.bytes();
    std::vector<std::vector<std::uint8_t>> rows;
    std::vector<std::uint8_t> row(toSize(merged.width()));
    for (std::size_t channel = 0; channel < channels; ++channel) {
        for (int y = 0; y < merged.height(); ++y) {
            const std::size_t start = toSize(y) * toSize(merged.width()) * domain::bytesPerPixel;
            for (std::size_t x = 0; x < row.size(); ++x) {
                const std::size_t pixel = start + x * domain::bytesPerPixel;
                const unsigned alpha = bytes[pixel + alphaChannel];
                const unsigned value = bytes[pixel + channel];
                row[x] = channel == alphaChannel || alpha == 255
                    ? static_cast<std::uint8_t>(value)
                    : static_cast<std::uint8_t>((value * alpha + 255 * (255 - alpha) + 127) / 255);
            }
            rows.push_back(packBits(row));
        }
    }
    out.u16(1);
    addPackedRows(out, rows);
}

void addLayer(
    Output &info, std::vector<std::vector<std::uint8_t>> &channelData, const domain::Layer &layer)
{
    // só a caixa do que aparece vai para o arquivo: margens vazias não ocupam lugar
    const auto box = layer.pixels.opaqueBounds();
    const PixelRect area = box.value_or(PixelRect {});
    const std::optional<RgbaImage> content =
        box.has_value() ? std::optional(layer.pixels.region(*box)) : std::nullopt;
    std::array<std::size_t, 4> lengths {};
    for (std::size_t index = 0; index < layerChannels.size(); ++index) {
        channelData.push_back(
            packedPlane(content.has_value() ? &*content : nullptr, layerChannels.at(index)));
        lengths.at(index) = channelData.back().size();
    }
    info.i32(layer.offsetY + area.top);
    info.i32(layer.offsetX + area.left);
    info.i32(layer.offsetY + area.bottom);
    info.i32(layer.offsetX + area.right);
    info.u16(4);
    for (std::size_t index = 0; index < lengths.size(); ++index) {
        info.i16(static_cast<int>(index) - 1);
        info.u32(static_cast<std::uint32_t>(lengths.at(index)));
    }
    const QString name = QString::fromStdString(layer.name);
    Output extra;
    extra.u32(0);
    extra.u32(0);
    extra.pascal(name);
    extra.ascii("8BIM");
    extra.ascii("luni");
    extra.unicode(name);

    info.ascii("8BIM");
    info.ascii(psdBlendKey(layer.blend));
    info.u8(static_cast<unsigned>(std::lround(layer.opacity * 255)));
    info.u8(0);
    info.u8(layer.visible ? 0 : 2);
    info.u8(0);
    info.u32(static_cast<std::uint32_t>(extra.size()));
    info.add(extra.take());
}

} // namespace

std::vector<std::uint8_t> writePsd(const domain::Document &document)
{
    const RgbaImage merged = domain::flattened(document);
    const bool transparent = merged.hasTransparency();
    Output out;
    out.ascii("8BPS");
    out.u16(1);
    out.zeros(6);
    out.u16(transparent ? 4 : 3);
    out.u32(static_cast<std::uint32_t>(merged.height()));
    out.u32(static_cast<std::uint32_t>(merged.width()));
    out.u16(8);
    out.u16(3);
    out.u32(0);
    out.u32(0);

    Output info;
    // a contagem negativa diz que a figura pronta tem transparência
    const int count = domain::toInt(document.layers().size());
    info.i16(transparent ? -count : count);
    std::vector<std::vector<std::uint8_t>> channelData;
    for (const domain::Layer &layer : document.layers()) {
        addLayer(info, channelData, layer);
    }
    for (const auto &data : channelData) {
        info.add(data);
    }
    info.zeros((4 - info.size() % 4) % 4);

    out.u32(static_cast<std::uint32_t>(4 + info.size() + 4));
    out.u32(static_cast<std::uint32_t>(info.size()));
    out.add(info.take());
    out.u32(0);
    addMerged(out, merged, transparent);
    return out.take();
}

} // namespace click::infrastructure
