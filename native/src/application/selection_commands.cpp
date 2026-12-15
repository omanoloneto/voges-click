#include "application/selection_commands.h"

#include "application/tile_painting.h"
#include "domain/layer_room.h"
#include "domain/numeric.h"
#include "domain/picture_limits.h"

#include <algorithm>

namespace click::application {

namespace {

using domain::PixelRect;

bool cover(
    PictureHistory &history, Workers &workers, domain::Rgba color, const domain::Selection *inside)
{
    const domain::Layer &active = history.activeLayer();
    if (!active.visible) {
        return false;
    }
    const domain::Document &picture = history.picture();
    const PixelRect whole {
        .left = 0, .top = 0, .right = picture.width(), .bottom = picture.height()};
    const domain::Layer before = domain::grownTo(active, domain::roomFor(active, whole));
    domain::Layer live = before;
    // pinta por cima, como o drawPaint do 1.x; transparente apaga
    repaint(
        before, live, whole, workers,
        [color](domain::RgbaImage &pixels, int, int, const PixelRect &) {
            const auto bytes = pixels.bytes();
            for (std::size_t at = 0; at < bytes.size(); at += domain::bytesPerPixel) {
                bytes[at] = color.r;
                bytes[at + 1] = color.g;
                bytes[at + 2] = color.b;
                bytes[at + 3] = color.a;
            }
        },
        inside);
    history.commit(picture.replacing(live));
    return true;
}

} // namespace

bool fillSelected(
    PictureHistory &history, Workers &workers, domain::Rgba color, const domain::Selection *inside)
{
    color.a = 255;
    return cover(history, workers, color, inside);
}

bool clearSelected(PictureHistory &history, Workers &workers, const domain::Selection &inside)
{
    return cover(history, workers, {}, &inside);
}

} // namespace click::application
