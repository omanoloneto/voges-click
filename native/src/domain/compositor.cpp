#include "domain/compositor.h"

#include "domain/blending.h"
#include "domain/numeric.h"
#include "domain/picture_limits.h"

#include <cassert>
#include <cstddef>

namespace click::domain {

namespace {

// Mistura em shown, que mostra area da figura, o que a camada pinta ali.
void blendLayer(const Layer &layer, const PixelRect &area, RgbaImage &shown)
{
    const PixelRect covered = layer.bounds().intersected(area);
    if (covered.isEmpty()) {
        return;
    }
    layer.pixels.visitTiles(covered.translated(-layer.offsetX, -layer.offsetY),
        [&layer, &area, &shown](
            const Tile &tile, const PixelRect &part, int tileLeft, int tileTop) {
            const std::size_t rowBytes = toSize(part.width()) * bytesPerPixel;
            const int shownLeft = part.left + layer.offsetX - area.left;
            for (int y = part.top; y < part.bottom; ++y) {
                const std::size_t from =
                    (toSize(y - tileTop) * toSize(tile.width()) + toSize(part.left - tileLeft))
                    * bytesPerPixel;
                const std::size_t to = (toSize(y + layer.offsetY - area.top) * toSize(shown.width())
                                           + toSize(shownLeft))
                    * bytesPerPixel;
                blendRow(layer.blend, layer.opacity, tile.bytes().subspan(from, rowBytes),
                    shown.bytes().subspan(to, rowBytes));
            }
        });
}

} // namespace

RgbaImage composite(const Document &document, const PixelRect &area)
{
    assert(!area.isEmpty());
    assert((PixelRect {.left = 0, .top = 0, .right = document.width(), .bottom = document.height()}
            .contains(area)));
    RgbaImage shown(area.width(), area.height());
    for (const Layer &layer : document.layers()) {
        if (layer.visible) {
            blendLayer(layer, area, shown);
        }
    }
    return shown;
}

Rgba shownAt(const Document &document, int x, int y)
{
    return composite(document, {.left = x, .top = y, .right = x + 1, .bottom = y + 1}).pixel(0, 0);
}

RgbaImage flattened(const Document &document)
{
    return composite(
        document, {.left = 0, .top = 0, .right = document.width(), .bottom = document.height()});
}

} // namespace click::domain
