#pragma once

namespace click::domain {

// Retângulo de pixels; right e bottom ficam logo depois do último pixel.
struct PixelRect {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;

    [[nodiscard]] constexpr int width() const noexcept { return right - left; }
    [[nodiscard]] constexpr int height() const noexcept { return bottom - top; }

    friend bool operator==(const PixelRect &, const PixelRect &) = default;
};

} // namespace click::domain
