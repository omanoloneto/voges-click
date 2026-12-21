#include "application/color_adjustment.h"

#include "domain/picture_limits.h"

#include <exception>
#include <unordered_map>
#include <utility>
#include <vector>

namespace click::application {

namespace {

using domain::PixelRect;
using domain::TiledImage;

struct Part {
    std::size_t index;
    PixelRect area;
};

struct Work {
    std::vector<Part> parts;
    std::vector<std::pair<std::size_t, std::size_t>> copies;
};

// Numa folha de uma cor só, milhares de posições podem dividir o mesmo tile.
Work split(const std::vector<TiledImage::PlacedTile> &tiles, const PixelRect &area, bool hasMask)
{
    constexpr PixelRect whole {.right = domain::tileSize, .bottom = domain::tileSize};
    std::unordered_map<const domain::Tile *, std::size_t> first;
    Work work;
    for (std::size_t index = 0; index < tiles.size(); ++index) {
        const auto &placed = tiles[index];
        const PixelRect part = area.translated(-placed.left, -placed.top).intersected(whole);
        if (part.isEmpty()) {
            continue;
        }
        if (!hasMask && part == whole) {
            const auto [found, inserted] = first.try_emplace(placed.tile.get(), index);
            if (!inserted) {
                work.copies.emplace_back(index, found->second);
                continue;
            }
        }
        work.parts.push_back({.index = index, .area = part});
    }
    return work;
}

} // namespace

ColorAdjustment::ColorAdjustment(
    const PictureHistory &history, std::shared_ptr<const domain::Selection> inside)
    : m_before(history.activeLayer())
    , m_inside(std::move(inside))
    , m_area {.right = history.picture().width(), .bottom = history.picture().height()}
{
    if (m_inside != nullptr) {
        m_area = m_area.intersected(m_inside->bounds());
    }
    m_area = m_area.intersected(m_before.bounds()).translated(-m_before.offsetX, -m_before.offsetY);
}

std::expected<domain::Layer, AdjustmentFailure> ColorAdjustment::render(
    const domain::ColorMatrix &matrix, Workers &workers,
    const std::function<bool()> &cancelled) const
{
    try {
        if (!m_before.visible || m_area.isEmpty() || matrix == domain::identityMatrix) {
            return m_before;
        }
        auto tiles = m_before.pixels.placedTiles();
        const Work work = split(tiles, m_area, m_inside != nullptr);
        workers.run(
            work.parts.size(), [this, &matrix, &tiles, &work, &cancelled](std::size_t index) {
                if (cancelled && cancelled()) {
                    return;
                }
                const Part &part = work.parts[index];
                auto &placed = tiles[part.index];
                domain::Tile next = *placed.tile;
                domain::adjustColors(next, part.area, matrix);
                if (m_inside != nullptr) {
                    m_inside->keepInside(next, *placed.tile, placed.left + m_before.offsetX,
                        placed.top + m_before.offsetY);
                }
                if (next != *placed.tile) {
                    placed.tile = std::make_shared<const domain::Tile>(std::move(next));
                }
            });
        if (cancelled && cancelled()) {
            return std::unexpected(AdjustmentFailure::Cancelled);
        }
        for (const auto &[copy, first] : work.copies) {
            tiles[copy].tile = tiles[first].tile;
        }
        domain::Layer adjusted = m_before;
        adjusted.pixels = m_before.pixels.withTiles(tiles);
        return adjusted;
    } catch (const std::exception &) {
        return std::unexpected(AdjustmentFailure::OutOfMemory);
    }
}

bool applyAdjustment(PictureHistory &history, const domain::Layer &adjusted)
{
    const domain::Layer &before = history.activeLayer();
    if (adjusted.id != before.id || !adjusted.pixels.changedSince(before.pixels).has_value()) {
        return false;
    }
    history.commit(history.picture().replacing(adjusted));
    return true;
}

} // namespace click::application
