#pragma once

namespace click::domain {

// Um lugar na figura, em pixels, que pode cair entre dois deles.
struct Point {
    double x = 0;
    double y = 0;

    friend constexpr Point operator+(Point a, Point b) noexcept
    {
        return {.x = a.x + b.x, .y = a.y + b.y};
    }
    friend constexpr Point operator-(Point a, Point b) noexcept
    {
        return {.x = a.x - b.x, .y = a.y - b.y};
    }
    friend bool operator==(const Point &, const Point &) = default;
};

// Um retângulo em pé, com lados que podem cair entre dois pixels.
struct Rect {
    double left = 0;
    double top = 0;
    double right = 0;
    double bottom = 0;

    [[nodiscard]] constexpr double width() const noexcept { return right - left; }
    [[nodiscard]] constexpr double height() const noexcept { return bottom - top; }
    [[nodiscard]] constexpr Point topLeft() const noexcept { return {.x = left, .y = top}; }
    [[nodiscard]] constexpr Point center() const noexcept
    {
        return {.x = (left + right) / 2, .y = (top + bottom) / 2};
    }

    friend bool operator==(const Rect &, const Rect &) = default;
};

// Leva um ponto a outro girando, esticando e deslocando:
// x' = a·x + c·y + tx e y' = b·x + d·y + ty.
struct Affine {
    double a = 1;
    double b = 0;
    double c = 0;
    double d = 1;
    double tx = 0;
    double ty = 0;

    [[nodiscard]] constexpr Point map(Point point) const noexcept
    {
        return {.x = a * point.x + c * point.y + tx, .y = b * point.x + d * point.y + ty};
    }
};

} // namespace click::domain
