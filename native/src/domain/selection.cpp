#include "domain/selection.h"

#include "domain/numeric.h"
#include "domain/picture_limits.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace click::domain {

namespace {

// a borda suave é a média de tantas linhas dentro de cada pixel; na horizontal a conta é exata
constexpr int subRows = 4;

PixelRect pictureOf(int width, int height)
{
    return {.left = 0, .top = 0, .right = width, .bottom = height};
}

std::uint8_t toByte(double coverage)
{
    return static_cast<std::uint8_t>(std::lround(std::clamp(coverage, 0.0, 1.0) * 255));
}

} // namespace

Selection::Selection(
    int pictureWidth, int pictureHeight, PixelRect bounds, std::vector<std::uint8_t> mask)
    : m_pictureWidth(pictureWidth)
    , m_pictureHeight(pictureHeight)
    , m_bounds(bounds)
    , m_mask(std::move(mask))
{
}

std::optional<Selection> Selection::trimmed(
    int pictureWidth, int pictureHeight, const PixelRect &bounds, std::vector<std::uint8_t> mask)
{
    const int width = bounds.width();
    int top = bounds.height();
    int bottom = 0;
    int left = width;
    int right = 0;
    for (int y = 0; y < bounds.height(); ++y) {
        for (int x = 0; x < width; ++x) {
            if (mask[toSize(y) * toSize(width) + toSize(x)] != 0) {
                top = std::min(top, y);
                bottom = std::max(bottom, y + 1);
                left = std::min(left, x);
                right = std::max(right, x + 1);
            }
        }
    }
    if (top >= bottom) {
        return std::nullopt;
    }
    if (left == 0 && top == 0 && right == width && bottom == bounds.height()) {
        return Selection(pictureWidth, pictureHeight, bounds, std::move(mask));
    }
    const PixelRect tight {.left = bounds.left + left,
        .top = bounds.top + top,
        .right = bounds.left + right,
        .bottom = bounds.top + bottom};
    std::vector<std::uint8_t> cut(toSize(tight.width()) * toSize(tight.height()));
    for (int y = 0; y < tight.height(); ++y) {
        const auto from = mask.begin()
            + static_cast<std::ptrdiff_t>(toSize(y + top) * toSize(width) + toSize(left));
        std::copy_n(from, tight.width(),
            cut.begin() + static_cast<std::ptrdiff_t>(toSize(y) * toSize(tight.width())));
    }
    return Selection(pictureWidth, pictureHeight, tight, std::move(cut));
}

std::optional<Selection> Selection::rectangle(
    int pictureWidth, int pictureHeight, const PixelRect &box)
{
    const PixelRect inside = box.intersected(pictureOf(pictureWidth, pictureHeight));
    if (inside.isEmpty()) {
        return std::nullopt;
    }
    return Selection(pictureWidth, pictureHeight, inside,
        std::vector<std::uint8_t>(toSize(inside.width()) * toSize(inside.height()), 255));
}

std::optional<Selection> Selection::ellipse(
    int pictureWidth, int pictureHeight, const PixelRect &box)
{
    if (box.isEmpty()) {
        return std::nullopt;
    }
    // uma elipse de tantos lados não se distingue da curva, nem na figura de 30 000 px
    constexpr int sides = 512;
    std::vector<Point> points;
    points.reserve(sides);
    const double middleX = (box.left + box.right) / 2.0;
    const double middleY = (box.top + box.bottom) / 2.0;
    for (int side = 0; side < sides; ++side) {
        const double angle = 2 * std::numbers::pi * side / sides;
        points.push_back({.x = middleX + std::cos(angle) * box.width() / 2.0,
            .y = middleY + std::sin(angle) * box.height() / 2.0});
    }
    return polygon(pictureWidth, pictureHeight, points);
}

namespace {

struct Crossing {
    double x;
    int winding;
};

// Onde as arestas do polígono cruzam a linha y, com o sentido de cada uma, da esquerda para a
// direita.
void crossingsAt(std::span<const Point> points, double y, std::vector<Crossing> &crossings)
{
    crossings.clear();
    for (std::size_t at = 0; at < points.size(); ++at) {
        const Point &a = points[at];
        const Point &b = points[(at + 1) % points.size()];
        if ((a.y <= y) == (b.y <= y)) {
            continue;
        }
        const double x = a.x + (y - a.y) / (b.y - a.y) * (b.x - a.x);
        crossings.push_back({.x = x, .winding = b.y > a.y ? 1 : -1});
    }
    std::ranges::sort(crossings, {}, &Crossing::x);
}

// Soma em line, que cobre de left a right, o tanto de cada pixel que fica entre from e to.
void addSpan(std::span<float> line, int left, double from, double to)
{
    for (auto x = static_cast<int>(std::floor(from)); x < to; ++x) {
        const double overlap = std::min(to, x + 1.0) - std::max(from, static_cast<double>(x));
        if (overlap > 0) {
            line[toSize(x - left)] += static_cast<float>(overlap / subRows);
        }
    }
}

PixelRect boxAround(std::span<const Point> points)
{
    double minX = points.front().x;
    double maxX = minX;
    double minY = points.front().y;
    double maxY = minY;
    for (const Point &point : points) {
        minX = std::min(minX, point.x);
        maxX = std::max(maxX, point.x);
        minY = std::min(minY, point.y);
        maxY = std::max(maxY, point.y);
    }
    return {.left = static_cast<int>(std::floor(minX)),
        .top = static_cast<int>(std::floor(minY)),
        .right = static_cast<int>(std::ceil(maxX)),
        .bottom = static_cast<int>(std::ceil(maxY))};
}

} // namespace

std::optional<Selection> Selection::polygon(
    int pictureWidth, int pictureHeight, std::span<const Point> points)
{
    if (points.size() < 3) {
        return std::nullopt;
    }
    const PixelRect bounds = boxAround(points).intersected(pictureOf(pictureWidth, pictureHeight));
    if (bounds.isEmpty()) {
        return std::nullopt;
    }
    const auto width = toSize(bounds.width());
    std::vector<float> coverage(width * toSize(bounds.height()));
    std::vector<Crossing> crossings;
    const auto left = static_cast<double>(bounds.left);
    const auto right = static_cast<double>(bounds.right);
    for (int row = bounds.top; row < bounds.bottom; ++row) {
        const std::span line = std::span(coverage).subspan(toSize(row - bounds.top) * width, width);
        for (int sub = 0; sub < subRows; ++sub) {
            crossingsAt(points, row + (sub + 0.5) / subRows, crossings);
            // vale o que dá voltas: entre dois cruzamentos, dentro se a soma dos sentidos não é
            // zero
            int winding = 0;
            for (std::size_t at = 0; at + 1 < crossings.size(); ++at) {
                winding += crossings[at].winding;
                if (winding != 0) {
                    addSpan(line, bounds.left, std::clamp(crossings[at].x, left, right),
                        std::clamp(crossings[at + 1].x, left, right));
                }
            }
        }
    }
    std::vector<std::uint8_t> mask(coverage.size());
    std::ranges::transform(coverage, mask.begin(), [](float value) { return toByte(value); });
    return trimmed(pictureWidth, pictureHeight, bounds, std::move(mask));
}

Selection Selection::all(int pictureWidth, int pictureHeight)
{
    const PixelRect picture = pictureOf(pictureWidth, pictureHeight);
    return {pictureWidth, pictureHeight, picture,
        std::vector<std::uint8_t>(toSize(picture.width()) * toSize(picture.height()), 255)};
}

std::uint8_t Selection::at(int x, int y) const noexcept
{
    if (x < m_bounds.left || y < m_bounds.top || x >= m_bounds.right || y >= m_bounds.bottom) {
        return 0;
    }
    return m_mask[toSize(y - m_bounds.top) * toSize(m_bounds.width()) + toSize(x - m_bounds.left)];
}

Selection Selection::united(const Selection &other) const
{
    const PixelRect bounds = m_bounds.united(other.m_bounds);
    std::vector<std::uint8_t> mask(toSize(bounds.width()) * toSize(bounds.height()));
    for (int y = bounds.top; y < bounds.bottom; ++y) {
        for (int x = bounds.left; x < bounds.right; ++x) {
            mask[toSize(y - bounds.top) * toSize(bounds.width()) + toSize(x - bounds.left)] =
                std::max(at(x, y), other.at(x, y));
        }
    }
    return {m_pictureWidth, m_pictureHeight, bounds, std::move(mask)};
}

std::optional<Selection> Selection::without(const Selection &other) const
{
    std::vector<std::uint8_t> mask = m_mask;
    for (int y = m_bounds.top; y < m_bounds.bottom; ++y) {
        for (int x = m_bounds.left; x < m_bounds.right; ++x) {
            std::uint8_t &value = mask[toSize(y - m_bounds.top) * toSize(m_bounds.width())
                + toSize(x - m_bounds.left)];
            value = static_cast<std::uint8_t>(value * (255 - other.at(x, y)) / 255);
        }
    }
    return trimmed(m_pictureWidth, m_pictureHeight, m_bounds, std::move(mask));
}

std::optional<Selection> Selection::inverted() const
{
    const PixelRect picture = pictureOf(m_pictureWidth, m_pictureHeight);
    std::vector<std::uint8_t> mask(toSize(picture.width()) * toSize(picture.height()));
    for (int y = 0; y < picture.height(); ++y) {
        for (int x = 0; x < picture.width(); ++x) {
            mask[toSize(y) * toSize(picture.width()) + toSize(x)] =
                static_cast<std::uint8_t>(255 - at(x, y));
        }
    }
    return trimmed(m_pictureWidth, m_pictureHeight, picture, std::move(mask));
}

std::optional<Selection> Selection::transformed(const Affine &matrix) const
{
    const double determinant = matrix.a * matrix.d - matrix.b * matrix.c;
    if (std::abs(determinant) < 1e-12) {
        return std::nullopt;
    }
    const Affine back {.a = matrix.d / determinant,
        .b = -matrix.b / determinant,
        .c = -matrix.c / determinant,
        .d = matrix.a / determinant,
        .tx = (matrix.c * matrix.ty - matrix.d * matrix.tx) / determinant,
        .ty = (matrix.b * matrix.tx - matrix.a * matrix.ty) / determinant};
    const std::vector<Point> corners {matrix.map({.x = static_cast<double>(m_bounds.left),
                                          .y = static_cast<double>(m_bounds.top)}),
        matrix.map(
            {.x = static_cast<double>(m_bounds.right), .y = static_cast<double>(m_bounds.top)}),
        matrix.map(
            {.x = static_cast<double>(m_bounds.right), .y = static_cast<double>(m_bounds.bottom)}),
        matrix.map(
            {.x = static_cast<double>(m_bounds.left), .y = static_cast<double>(m_bounds.bottom)})};
    const PixelRect box =
        boxAround(corners).intersected(pictureOf(m_pictureWidth, m_pictureHeight));
    if (box.isEmpty()) {
        return std::nullopt;
    }
    // quanto do ponto (x, y) estava dentro, misturando os quatro pixels em volta
    const auto coverageAt = [this](double x, double y) {
        const double fx = x - 0.5;
        const double fy = y - 0.5;
        const auto x0 = static_cast<int>(std::floor(fx));
        const auto y0 = static_cast<int>(std::floor(fy));
        const double wx = fx - x0;
        const double wy = fy - y0;
        return at(x0, y0) * (1 - wx) * (1 - wy) + at(x0 + 1, y0) * wx * (1 - wy)
            + at(x0, y0 + 1) * (1 - wx) * wy + at(x0 + 1, y0 + 1) * wx * wy;
    };
    std::vector<std::uint8_t> mask(toSize(box.width()) * toSize(box.height()));
    for (int y = box.top; y < box.bottom; ++y) {
        for (int x = box.left; x < box.right; ++x) {
            const Point from = back.map({.x = x + 0.5, .y = y + 0.5});
            mask[toSize(y - box.top) * toSize(box.width()) + toSize(x - box.left)] =
                toByte(coverageAt(from.x, from.y) / 255);
        }
    }
    return trimmed(m_pictureWidth, m_pictureHeight, box, std::move(mask));
}

void Selection::keepInside(RgbaImage &painted, const RgbaImage &before, int left, int top) const
{
    for (int y = 0; y < painted.height(); ++y) {
        for (int x = 0; x < painted.width(); ++x) {
            const std::uint8_t inside = at(left + x, top + y);
            if (inside == 255) {
                continue;
            }
            const Rgba was = before.pixel(x, y);
            if (inside == 0) {
                painted.setPixel(x, y, was);
                continue;
            }
            // a mistura pré-multiplicada, para que a cor de um pixel transparente não vaze
            const Rgba now = painted.pixel(x, y);
            const double weight = inside / 255.0;
            const double alpha = was.a + (now.a - was.a) * weight;
            if (alpha <= 0) {
                painted.setPixel(x, y, {});
                continue;
            }
            const auto mix = [&](std::uint8_t a, std::uint8_t b) {
                const double premultiplied = a * was.a + (b * now.a - a * was.a) * weight;
                return static_cast<std::uint8_t>(
                    std::lround(std::clamp(premultiplied / alpha, 0.0, 255.0)));
            };
            painted.setPixel(x, y,
                {.r = mix(was.r, now.r),
                    .g = mix(was.g, now.g),
                    .b = mix(was.b, now.b),
                    .a = static_cast<std::uint8_t>(std::lround(alpha))});
        }
    }
}

std::vector<Selection::Segment> Selection::outline() const
{
    const auto inside = [this](int x, int y) { return at(x, y) >= 128; };
    std::vector<Segment> segments;
    // os lados de cima e de baixo, juntando os vizinhos numa linha só
    for (int y = m_bounds.top; y <= m_bounds.bottom; ++y) {
        int start = 0;
        bool open = false;
        for (int x = m_bounds.left; x <= m_bounds.right; ++x) {
            const bool edge = x < m_bounds.right && inside(x, y) != inside(x, y - 1);
            if (edge && !open) {
                start = x;
                open = true;
            } else if (!edge && open) {
                segments.push_back({{.x = static_cast<double>(start), .y = static_cast<double>(y)},
                    {.x = static_cast<double>(x), .y = static_cast<double>(y)}});
                open = false;
            }
        }
    }
    for (int x = m_bounds.left; x <= m_bounds.right; ++x) {
        int start = 0;
        bool open = false;
        for (int y = m_bounds.top; y <= m_bounds.bottom; ++y) {
            const bool edge = y < m_bounds.bottom && inside(x, y) != inside(x - 1, y);
            if (edge && !open) {
                start = y;
                open = true;
            } else if (!edge && open) {
                segments.push_back({{.x = static_cast<double>(x), .y = static_cast<double>(start)},
                    {.x = static_cast<double>(x), .y = static_cast<double>(y)}});
                open = false;
            }
        }
    }
    return segments;
}

} // namespace click::domain
