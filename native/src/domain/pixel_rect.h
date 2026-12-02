#pragma once

#include <algorithm>

namespace click::domain {

// Retângulo de pixels; right e bottom ficam logo depois do último pixel.
struct PixelRect {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;

    [[nodiscard]] constexpr int width() const noexcept { return right - left; }
    [[nodiscard]] constexpr int height() const noexcept { return bottom - top; }

    [[nodiscard]] constexpr bool isEmpty() const noexcept { return right <= left || bottom <= top; }

    [[nodiscard]] constexpr bool contains(const PixelRect &other) const noexcept
    {
        return other.left >= left && other.top >= top && other.right <= right
            && other.bottom <= bottom;
    }

    // A parte comum aos dois; vazia (isEmpty) quando não se tocam.
    [[nodiscard]] constexpr PixelRect intersected(const PixelRect &other) const noexcept
    {
        return {.left = std::max(left, other.left),
            .top = std::max(top, other.top),
            .right = std::min(right, other.right),
            .bottom = std::min(bottom, other.bottom)};
    }

    // A menor caixa que contém os dois.
    [[nodiscard]] constexpr PixelRect united(const PixelRect &other) const noexcept
    {
        return {.left = std::min(left, other.left),
            .top = std::min(top, other.top),
            .right = std::max(right, other.right),
            .bottom = std::max(bottom, other.bottom)};
    }

    [[nodiscard]] constexpr PixelRect translated(int dx, int dy) const noexcept
    {
        return {.left = left + dx, .top = top + dy, .right = right + dx, .bottom = bottom + dy};
    }

    friend bool operator==(const PixelRect &, const PixelRect &) = default;
};

} // namespace click::domain
