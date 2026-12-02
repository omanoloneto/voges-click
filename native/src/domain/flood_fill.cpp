#include "domain/flood_fill.h"

#include "domain/numeric.h"

#include <algorithm>
#include <cstdlib>

namespace click::domain {

namespace {

class Filler {
public:
    Filler(const RgbaImage &image, int x, int y, int tolerance)
        : m_image(image)
        , m_target(image.pixel(x, y))
        , m_tolerance(tolerance)
        , m_mask(toSize(image.width()) * toSize(image.height()), 0)
        , m_bounds {.left = x, .top = y, .right = x + 1, .bottom = y + 1}
    {
        m_seeds.push_back({.x = x, .y = y});
    }

    FillArea run()
    {
        while (!m_seeds.empty()) {
            const Point seed = m_seeds.back();
            m_seeds.pop_back();
            if (matches(seed.x, seed.y)) {
                fillRun(seed);
            }
        }
        return {.mask = std::move(m_mask), .bounds = m_bounds};
    }

private:
    struct Point {
        int x;
        int y;
    };

    [[nodiscard]] std::size_t maskIndex(int x, int y) const
    {
        return toSize(y) * toSize(m_image.width()) + toSize(x);
    }

    [[nodiscard]] bool within(int value, int target) const
    {
        return std::abs(value - target) <= m_tolerance;
    }

    [[nodiscard]] bool matches(int x, int y) const
    {
        if (m_mask[maskIndex(x, y)] != 0) {
            return false;
        }
        const Rgba color = m_image.pixel(x, y);
        // pixels transparentes combinam entre si, seja qual for a cor que guardam
        if (m_target.a == 0 && color.a == 0) {
            return true;
        }
        return within(color.r, m_target.r) && within(color.g, m_target.g)
            && within(color.b, m_target.b) && within(color.a, m_target.a);
    }

    void fillRun(Point seed)
    {
        int left = seed.x;
        int right = seed.x;
        while (left > 0 && matches(left - 1, seed.y)) {
            --left;
        }
        while (right < m_image.width() - 1 && matches(right + 1, seed.y)) {
            ++right;
        }
        for (int x = left; x <= right; ++x) {
            m_mask[maskIndex(x, seed.y)] = 1;
        }
        m_bounds.left = std::min(m_bounds.left, left);
        m_bounds.right = std::max(m_bounds.right, right + 1);
        m_bounds.top = std::min(m_bounds.top, seed.y);
        m_bounds.bottom = std::max(m_bounds.bottom, seed.y + 1);

        seedRow(left, right, seed.y - 1);
        seedRow(left, right, seed.y + 1);
    }

    // Uma semente por trecho contínuo da linha vizinha que ainda combina.
    void seedRow(int left, int right, int y)
    {
        if (y < 0 || y >= m_image.height()) {
            return;
        }
        bool inRun = false;
        for (int x = left; x <= right; ++x) {
            const bool ok = matches(x, y);
            if (ok && !inRun) {
                m_seeds.push_back({.x = x, .y = y});
            }
            inRun = ok;
        }
    }

    const RgbaImage &m_image;
    Rgba m_target;
    int m_tolerance;
    std::vector<std::uint8_t> m_mask;
    PixelRect m_bounds;
    std::vector<Point> m_seeds;
};

} // namespace

std::optional<FillArea> fillArea(const RgbaImage &image, int x, int y, int tolerance)
{
    if (!image.contains(x, y)) {
        return std::nullopt;
    }
    return Filler(image, x, y, tolerance).run();
}

std::optional<FillPatch> fillPatch(const RgbaImage &image, int x, int y, Rgba color, int tolerance)
{
    const auto area = fillArea(image, x, y, tolerance);
    if (!area.has_value()) {
        return std::nullopt;
    }
    const PixelRect &bounds = area->bounds;
    FillPatch patch {.pixels = RgbaImage(bounds.width(), bounds.height()),
        .left = bounds.left,
        .top = bounds.top};
    for (int row = 0; row < bounds.height(); ++row) {
        for (int column = 0; column < bounds.width(); ++column) {
            const std::size_t at =
                toSize(bounds.top + row) * toSize(image.width()) + toSize(bounds.left + column);
            if (area->mask[at] != 0) {
                patch.pixels.setPixel(column, row, color);
            }
        }
    }
    return patch;
}

} // namespace click::domain
