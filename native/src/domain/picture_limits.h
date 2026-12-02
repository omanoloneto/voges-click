#pragma once

#include <cstdint>

namespace click::domain {

constexpr int tileSize = 256;

// o PSD limita a 30 000 px por lado; acima disso é PSB, que ainda não lemos
constexpr int maxPictureSide = 30'000;

constexpr int bytesPerPixel = 4;

constexpr std::int64_t tileBytes = std::int64_t {tileSize} * tileSize * bytesPerPixel;

// Conta em 64 bits: 30 000 × 30 000 × 4 não cabe em int.
[[nodiscard]] constexpr std::int64_t pictureBytes(int width, int height) noexcept
{
    return std::int64_t {width} * std::int64_t {height} * bytesPerPixel;
}

[[nodiscard]] constexpr bool isValidPictureSize(int width, int height) noexcept
{
    return width > 0 && height > 0 && width <= maxPictureSide && height <= maxPictureSide;
}

} // namespace click::domain
