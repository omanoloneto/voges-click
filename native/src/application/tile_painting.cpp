#include "application/tile_painting.h"

#include "domain/picture_limits.h"

#include <optional>
#include <vector>

namespace click::application {

using domain::PixelRect;

void repaint(const domain::Layer &before, domain::Layer &live, const PixelRect &area,
    Workers &workers, const Painter &paint, const domain::Selection *inside)
{
    const PixelRect reach = inside == nullptr ? area : area.intersected(inside->bounds());
    const PixelRect local =
        reach.intersected(before.bounds()).translated(-before.offsetX, -before.offsetY);
    if (local.isEmpty()) {
        return;
    }
    std::vector<PixelRect> pieces;
    const auto first = [](int value) {
        return value - (((value % domain::tileSize) + domain::tileSize) % domain::tileSize);
    };
    for (int top = first(local.top); top < local.bottom; top += domain::tileSize) {
        for (int left = first(local.left); left < local.right; left += domain::tileSize) {
            const PixelRect piece = local.intersected({.left = left,
                .top = top,
                .right = left + domain::tileSize,
                .bottom = top + domain::tileSize});
            if (!piece.isEmpty()) {
                pieces.push_back(piece);
            }
        }
    }
    std::vector<std::optional<domain::RgbaImage>> patches(pieces.size());
    workers.run(pieces.size(), [&before, &pieces, &patches, &paint, inside](std::size_t index) {
        const PixelRect &piece = pieces[index];
        domain::RgbaImage patch = before.pixels.region(piece);
        const PixelRect inPicture = piece.translated(before.offsetX, before.offsetY);
        if (inside == nullptr) {
            paint(patch, inPicture.left, inPicture.top, inPicture);
        } else {
            const domain::RgbaImage was = patch;
            paint(patch, inPicture.left, inPicture.top, inPicture);
            inside->keepInside(patch, was, inPicture.left, inPicture.top);
        }
        patches[index] = std::move(patch);
    });
    for (std::size_t index = 0; index < pieces.size(); ++index) {
        if (const auto &patch = patches[index]; patch.has_value()) {
            live.pixels = live.pixels.patched(*patch, pieces[index].left, pieces[index].top);
        }
    }
}

} // namespace click::application
