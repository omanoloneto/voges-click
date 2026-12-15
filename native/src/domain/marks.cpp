#include "domain/marks.h"

#include "domain/blending.h"
#include "domain/numeric.h"
#include "domain/picture_limits.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace click::domain {

namespace {

double clamp01(double value) noexcept
{
    return std::clamp(value, 0.0, 1.0);
}

PixelRect outward(double left, double top, double right, double bottom) noexcept
{
    return {.left = static_cast<int>(std::floor(left)),
        .top = static_cast<int>(std::floor(top)),
        .right = static_cast<int>(std::ceil(right)),
        .bottom = static_cast<int>(std::ceil(bottom))};
}

std::uint8_t channel(double value) noexcept
{
    return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0, 255.0)));
}

// Pinta, por cima de pixels, a cor que colorAt dá no meio de cada pixel da figura em area. Um
// template, e não std::function: a cor é pedida uma vez por pixel.
template <typename ColorAt>
void paintOver(RgbaImage &pixels, int left, int top, const PixelRect &area, const ColorAt &colorAt)
{
    const PixelRect inside = area.intersected({.left = left,
        .top = top,
        .right = left + pixels.width(),
        .bottom = top + pixels.height()});
    if (inside.isEmpty()) {
        return;
    }
    std::vector<std::uint8_t> row(toSize(inside.width()) * bytesPerPixel);
    const std::size_t rowBytes = row.size();
    for (int y = inside.top; y < inside.bottom; ++y) {
        for (int x = inside.left; x < inside.right; ++x) {
            const Rgba color = colorAt(x + 0.5, y + 0.5);
            const std::size_t at = toSize(x - inside.left) * bytesPerPixel;
            row[at] = color.r;
            row[at + 1] = color.g;
            row[at + 2] = color.b;
            row[at + 3] = color.a;
        }
        const std::size_t to =
            (toSize(y - top) * toSize(pixels.width()) + toSize(inside.left - left)) * bytesPerPixel;
        blendRow(BlendMode::Normal, 1, row, pixels.bytes().subspan(to, rowBytes));
    }
}

// A distância de (x, y) ao segmento de a a b.
double segmentDistance(Point a, Point b, double x, double y) noexcept
{
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    const double length = dx * dx + dy * dy;
    const double t = length == 0 ? 0 : clamp01(((x - a.x) * dx + (y - a.y) * dy) / length);
    return std::hypot(x - (a.x + t * dx), y - (a.y + t * dy));
}

// Negativa dentro da caixa, positiva fora; fora conta o eixo mais longe, o que dá os cantos em
// quina da borda.
double boxDistance(const Rect &box, double x, double y) noexcept
{
    const Point middle = box.center();
    const double qx = std::abs(x - middle.x) - box.width() / 2;
    const double qy = std::abs(y - middle.y) - box.height() / 2;
    return std::max(qx, qy);
}

// Negativa dentro, positiva fora: a conta da elipse dividida pela inclinação dela, que vale a
// distância perto da borda, onde a suavização acontece.
double ellipseDistance(const Rect &box, double x, double y) noexcept
{
    const Point middle = box.center();
    const double a = box.width() / 2;
    const double b = box.height() / 2;
    const double px = (x - middle.x) / a;
    const double py = (y - middle.y) / b;
    const double gradient = 2 * std::hypot(px / a, py / b);
    const double value = px * px + py * py - 1;
    return gradient == 0 ? -std::min(a, b) : value / gradient;
}

} // namespace

PixelRect ShapeMark::bounds() const noexcept
{
    const bool fills = filled && kind != ShapeKind::Line;
    const double reach = fills ? 1 : width / 2 + 1;
    return outward(std::min(start.x, end.x) - reach, std::min(start.y, end.y) - reach,
        std::max(start.x, end.x) + reach, std::max(start.y, end.y) + reach);
}

void ShapeMark::paint(RgbaImage &pixels, int left, int top, const PixelRect &area) const
{
    if (isEmpty()) {
        return;
    }
    const Rect box {.left = std::min(start.x, end.x),
        .top = std::min(start.y, end.y),
        .right = std::max(start.x, end.x),
        .bottom = std::max(start.y, end.y)};
    const bool fills = filled && kind != ShapeKind::Line;
    const double half = width / 2;
    // a borda passa a ser suave meio pixel para cada lado
    const auto cover = [&](double distance) {
        return fills ? clamp01(0.5 - distance) : clamp01(half - std::abs(distance) + 0.5);
    };
    paintOver(pixels, left, top, area.intersected(bounds()), [&](double x, double y) {
        double coverage = 0;
        switch (kind) {
        case ShapeKind::Line:
            coverage = clamp01(half - segmentDistance(start, end, x, y) + 0.5);
            break;
        case ShapeKind::Rectangle:
            coverage = box.width() == 0 || box.height() == 0
                ? clamp01(half - segmentDistance(start, end, x, y) + 0.5)
                : cover(boxDistance(box, x, y));
            break;
        case ShapeKind::Ellipse:
            coverage = box.width() == 0 || box.height() == 0
                ? clamp01(half - segmentDistance(start, end, x, y) + 0.5)
                : cover(ellipseDistance(box, x, y));
            break;
        }
        Rgba shown = color;
        shown.a = channel(color.a * coverage);
        return shown;
    });
}

void GradientMark::paint(RgbaImage &pixels, int left, int top, const PixelRect &clip) const
{
    if (isEmpty()) {
        return;
    }
    const double dx = end.x - start.x;
    const double dy = end.y - start.y;
    const double length = dx * dx + dy * dy;
    // as cores mudam canal a canal, sem pré-multiplicar, como o degradê do Skia no 1.x
    paintOver(pixels, left, top, clip.intersected(area), [&](double x, double y) {
        const double t = clamp01(((x - start.x) * dx + (y - start.y) * dy) / length);
        return Rgba {.r = channel(from.r + (to.r - from.r) * t),
            .g = channel(from.g + (to.g - from.g) * t),
            .b = channel(from.b + (to.b - from.b) * t),
            .a = channel(from.a + (to.a - from.a) * t)};
    });
}

Point snapped(Point point, double width) noexcept
{
    const bool odd = std::lround(width) % 2 != 0;
    const auto snap = [odd](double value) {
        return odd ? std::floor(value) + 0.5 : std::round(value);
    };
    return {.x = snap(point.x), .y = snap(point.y)};
}

Point constrained(Point start, Point end, ShapeKind kind) noexcept
{
    const Point delta = end - start;
    if (kind == ShapeKind::Line) {
        constexpr double step = std::numbers::pi / 4;
        const double angle = std::round(std::atan2(delta.y, delta.x) / step) * step;
        const double distance = std::hypot(delta.x, delta.y);
        return {
            .x = start.x + std::cos(angle) * distance, .y = start.y + std::sin(angle) * distance};
    }
    const double side = std::max(std::abs(delta.x), std::abs(delta.y));
    return {
        .x = start.x + (delta.x < 0 ? -side : side), .y = start.y + (delta.y < 0 ? -side : side)};
}

} // namespace click::domain
