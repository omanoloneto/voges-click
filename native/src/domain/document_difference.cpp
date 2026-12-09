#include "domain/document_difference.h"

#include <algorithm>

namespace click::domain {

namespace {

void include(std::optional<PixelRect> &total, const PixelRect &area)
{
    if (area.isEmpty()) {
        return;
    }
    total = total.has_value() ? total->united(area) : area;
}

const Layer *find(const Document &document, int id)
{
    const auto &layers = document.layers();
    const auto found = std::ranges::find(layers, id, &Layer::id);
    return found == layers.end() ? nullptr : &*found;
}

bool sameLook(const Layer &a, const Layer &b)
{
    return a.offsetX == b.offsetX && a.offsetY == b.offsetY && a.visible == b.visible
        && a.opacity == b.opacity && a.blend == b.blend;
}

// Os ids de document que também estão em other, na ordem de document.
std::vector<int> sharedIds(const Document &document, const Document &other)
{
    std::vector<int> ids;
    for (const Layer &layer : document.layers()) {
        if (find(other, layer.id) != nullptr) {
            ids.push_back(layer.id);
        }
    }
    return ids;
}

} // namespace

std::optional<PixelRect> changedArea(const Document &before, const Document &after)
{
    const PixelRect picture {.left = 0, .top = 0, .right = after.width(), .bottom = after.height()};
    if (before.width() != after.width() || before.height() != after.height()) {
        return picture;
    }
    std::optional<PixelRect> changed;
    // outra ordem das camadas que continuam muda o que aparece onde elas se cobrem
    const bool reordered = sharedIds(before, after) != sharedIds(after, before);
    for (const Layer &now : after.layers()) {
        const Layer *was = find(before, now.id);
        if (was == nullptr || reordered || !sameLook(*was, now)) {
            include(changed, now.bounds());
            if (was != nullptr) {
                include(changed, was->bounds());
            }
            continue;
        }
        if (!now.visible) {
            continue;
        }
        if (const auto pixels = now.pixels.changedSince(was->pixels); pixels.has_value()) {
            include(changed, pixels->translated(now.offsetX, now.offsetY));
        }
    }
    for (const Layer &gone : before.layers()) {
        if (find(after, gone.id) == nullptr) {
            include(changed, gone.bounds());
        }
    }
    if (!changed.has_value()) {
        return std::nullopt;
    }
    const PixelRect inside = changed->intersected(picture);
    return inside.isEmpty() ? std::nullopt : std::optional(inside);
}

} // namespace click::domain
