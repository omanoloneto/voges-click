#pragma once

#include "domain/color.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace click::domain {

// Pixels RGBA de alfa reto, linha a linha a partir do canto de cima à esquerda.
class RgbaImage {
public:
    // Nasce transparente. O tamanho precisa passar em isValidPictureSize.
    RgbaImage(int width, int height);

    [[nodiscard]] int width() const noexcept { return m_width; }
    [[nodiscard]] int height() const noexcept { return m_height; }

    [[nodiscard]] std::span<const std::uint8_t> bytes() const noexcept { return m_bytes; }
    [[nodiscard]] std::span<std::uint8_t> bytes() noexcept { return m_bytes; }

    [[nodiscard]] bool contains(int x, int y) const noexcept;

    // (x, y) precisa estar dentro da imagem.
    [[nodiscard]] Rgba pixel(int x, int y) const noexcept;
    void setPixel(int x, int y, Rgba color) noexcept;
    void fill(Rgba color) noexcept;

    [[nodiscard]] bool hasTransparency() const noexcept;

    friend bool operator==(const RgbaImage &, const RgbaImage &) = default;

private:
    [[nodiscard]] std::size_t offsetOf(int x, int y) const noexcept;

    int m_width;
    int m_height;
    std::vector<std::uint8_t> m_bytes;
};

} // namespace click::domain
