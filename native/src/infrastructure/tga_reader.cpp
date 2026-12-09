#include "infrastructure/tga_reader.h"

#include "domain/numeric.h"
#include "domain/picture_limits.h"
#include "infrastructure/byte_reader.h"

#include <array>
#include <cstddef>
#include <utility>
#include <vector>

namespace click::infrastructure {

namespace {

using application::ReadFailure;
using domain::Rgba;
using domain::RgbaImage;
using domain::toSize;

using Failure = std::unexpected<ReadFailure>;

constexpr std::uint8_t colorMapped = 1;
constexpr std::uint8_t trueColor = 2;
constexpr std::uint8_t grayscale = 3;
// os tipos comprimidos são os mesmos mais 8
constexpr std::uint8_t compressed = 8;
constexpr std::uint8_t rightToLeft = 0x10;
constexpr std::uint8_t topToBottom = 0x20;
constexpr std::uint8_t alphaBitsMask = 0x0F;
constexpr std::size_t longestPacket = 128;

struct Header {
    std::uint8_t idLength = 0;
    std::uint8_t colorMapType = 0;
    std::uint8_t imageType = 0;
    std::uint16_t mapFirst = 0;
    std::uint16_t mapLength = 0;
    std::uint8_t mapEntryBits = 0;
    int width = 0;
    int height = 0;
    std::uint8_t pixelBits = 0;
    std::uint8_t descriptor = 0;

    [[nodiscard]] std::uint8_t kind() const noexcept
    {
        return static_cast<std::uint8_t>(unsigned {imageType} & ~unsigned {compressed});
    }
    [[nodiscard]] bool isCompressed() const noexcept { return (imageType & compressed) != 0; }
    [[nodiscard]] bool hasAlpha() const noexcept { return (descriptor & alphaBitsMask) != 0; }
};

// O TGA é little endian; o ByteReader lê big endian.
std::uint16_t littleU16(ByteReader &input)
{
    const auto bytes = input.take(2);
    return bytes.empty()
        ? 0
        : static_cast<std::uint16_t>(unsigned {bytes[0]} | (unsigned {bytes[1]} << 8U));
}

std::uint8_t expandFive(unsigned value)
{
    return static_cast<std::uint8_t>((value << 3U) | (value >> 2U));
}

// Uma cor de 15 a 32 bits como o TGA guarda: azul, verde, vermelho, alfa.
Rgba colorOf(std::span<const std::uint8_t> bytes, bool alpha)
{
    switch (bytes.size()) {
    case 2: {
        const unsigned value = unsigned {bytes[0]} | (unsigned {bytes[1]} << 8U);
        return {.r = expandFive((value >> 10U) & 0x1FU),
            .g = expandFive((value >> 5U) & 0x1FU),
            .b = expandFive(value & 0x1FU),
            .a = static_cast<std::uint8_t>(!alpha || (value & 0x8000U) != 0 ? 255 : 0)};
    }
    case 3:
        return {.r = bytes[2], .g = bytes[1], .b = bytes[0], .a = 255};
    case 4:
        return {.r = bytes[2],
            .g = bytes[1],
            .b = bytes[0],
            .a = alpha ? bytes[3] : std::uint8_t {255}};
    default:
        return {};
    }
}

bool validEntryBits(std::uint8_t bits)
{
    return bits == 15 || bits == 16 || bits == 24 || bits == 32;
}

std::expected<Header, ReadFailure> readHeader(ByteReader &input)
{
    Header header;
    header.idLength = input.u8();
    header.colorMapType = input.u8();
    header.imageType = input.u8();
    header.mapFirst = littleU16(input);
    header.mapLength = littleU16(input);
    header.mapEntryBits = input.u8();
    input.skip(4);
    header.width = littleU16(input);
    header.height = littleU16(input);
    header.pixelBits = input.u8();
    header.descriptor = input.u8();
    if (input.failed() || header.colorMapType > 1 || header.width == 0 || header.height == 0) {
        return Failure(ReadFailure::NotAPicture);
    }
    const bool sound = [&header] {
        switch (header.kind()) {
        case colorMapped:
            return header.colorMapType == 1 && validEntryBits(header.mapEntryBits)
                && (header.pixelBits == 8 || header.pixelBits == 16);
        case trueColor:
            return validEntryBits(header.pixelBits);
        case grayscale:
            return header.pixelBits == 8 || header.pixelBits == 16;
        default:
            return false;
        }
    }();
    if (!sound || header.imageType > (grayscale | compressed)) {
        return Failure(ReadFailure::NotAPicture);
    }
    if (header.width > domain::maxPictureSide || header.height > domain::maxPictureSide) {
        return Failure(ReadFailure::TooLarge);
    }
    return header;
}

std::vector<Rgba> readColorMap(ByteReader &input, const Header &header)
{
    const std::size_t entryBytes = (header.mapEntryBits + 7U) / 8U;
    std::vector<Rgba> map(toSize(header.mapFirst) + header.mapLength);
    for (std::size_t index = header.mapFirst; index < map.size(); ++index) {
        // a paleta tem alfa só quando tem 32 bits
        map[index] = colorOf(input.take(entryBytes), header.mapEntryBits == 32);
    }
    return map;
}

class PixelSource {
public:
    PixelSource(ByteReader &input, const Header &header, std::vector<Rgba> map)
        : m_input(input)
        , m_header(header)
        , m_map(std::move(map))
        , m_bytes((header.pixelBits + 7U) / 8U)
    {
    }

    // A cor do pixel seguinte; preta e transparente quando os bytes acabam.
    [[nodiscard]] Rgba next()
    {
        if (!m_header.isCompressed()) {
            return decode(m_input.take(m_bytes));
        }
        if (m_left == 0) {
            const std::uint8_t packet = m_input.u8();
            m_left = (packet & 0x7FU) + 1U;
            m_repeats = (packet & 0x80U) != 0;
            if (m_repeats) {
                m_repeated = decode(m_input.take(m_bytes));
            }
        }
        --m_left;
        return m_repeats ? m_repeated : decode(m_input.take(m_bytes));
    }

private:
    [[nodiscard]] Rgba decode(std::span<const std::uint8_t> bytes) const
    {
        if (bytes.empty()) {
            return {};
        }
        switch (m_header.kind()) {
        case colorMapped: {
            const std::size_t index =
                bytes.size() == 1 ? bytes[0] : (unsigned {bytes[0]} | (unsigned {bytes[1]} << 8U));
            return index < m_map.size() ? m_map[index] : Rgba {};
        }
        case grayscale: {
            const std::uint8_t alpha = bytes.size() == 2 && m_header.hasAlpha() ? bytes[1] : 255;
            return {.r = bytes[0], .g = bytes[0], .b = bytes[0], .a = alpha};
        }
        default:
            return colorOf(bytes, m_header.hasAlpha());
        }
    }

    ByteReader &m_input;
    const Header &m_header;
    std::vector<Rgba> m_map;
    std::size_t m_bytes;
    std::size_t m_left = 0;
    bool m_repeats = false;
    Rgba m_repeated;
};

} // namespace

std::expected<RgbaImage, ReadFailure> readTga(
    std::span<const std::uint8_t> bytes, std::uint64_t memoryLimit)
{
    ByteReader input(bytes);
    const auto header = readHeader(input);
    if (!header.has_value()) {
        return Failure(header.error());
    }
    if (static_cast<std::uint64_t>(domain::pictureBytes(header->width, header->height)) * 2
        > memoryLimit) {
        return Failure(ReadFailure::TooLarge);
    }
    input.skip(header->idLength);
    std::vector<Rgba> map;
    if (header->colorMapType == 1) {
        const std::size_t entryBytes = (header->mapEntryBits + 7U) / 8U;
        if (!validEntryBits(header->mapEntryBits) || !input.has(entryBytes * header->mapLength)) {
            return Failure(ReadFailure::NotAPicture);
        }
        if (header->kind() == colorMapped) {
            map = readColorMap(input, *header);
        } else {
            input.skip(entryBytes * header->mapLength);
        }
    }
    // sem RLE, os pixels precisam estar todos no arquivo; com RLE, cada pacote
    // tem ao menos um byte de cabeçalho e uma cor para até 128 pixels
    const std::size_t pixels = toSize(header->width) * toSize(header->height);
    const std::size_t pixelBytes = (header->pixelBits + 7U) / 8U;
    const std::size_t needed = header->isCompressed()
        ? (pixels + longestPacket - 1) / longestPacket * (1 + pixelBytes)
        : pixels * pixelBytes;
    if (input.failed() || !input.has(needed)) {
        return Failure(ReadFailure::NotAPicture);
    }

    RgbaImage image(header->width, header->height);
    PixelSource source(input, *header, std::move(map));
    const bool fromTop = (header->descriptor & topToBottom) != 0;
    const bool fromRight = (header->descriptor & rightToLeft) != 0;
    for (int row = 0; row < header->height; ++row) {
        const int y = fromTop ? row : header->height - 1 - row;
        for (int column = 0; column < header->width; ++column) {
            const int x = fromRight ? header->width - 1 - column : column;
            image.setPixel(x, y, source.next());
        }
        if (input.failed()) {
            return Failure(ReadFailure::NotAPicture);
        }
    }
    return image;
}

} // namespace click::infrastructure
