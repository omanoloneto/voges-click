#include "application/fill.h"

#include "domain/blending.h"
#include "domain/flood_fill.h"
#include "domain/layer_room.h"
#include "domain/numeric.h"

#include <algorithm>

namespace click::application {

namespace {

using domain::PixelRect;
using domain::RgbaImage;
using domain::toSize;

// Os pixels da camada no tamanho da figura, transparentes onde ela não chega.
RgbaImage layerInPicture(const domain::Layer &layer, const PixelRect &picture)
{
    RgbaImage view(picture.width(), picture.height());
    const PixelRect part = layer.bounds().intersected(picture);
    if (part.isEmpty()) {
        return view;
    }
    const RgbaImage pixels = layer.pixels.region(part.translated(-layer.offsetX, -layer.offsetY));
    const std::size_t rowBytes = toSize(part.width()) * domain::bytesPerPixel;
    for (int row = 0; row < part.height(); ++row) {
        const auto from = pixels.bytes().subspan(toSize(row) * rowBytes, rowBytes);
        const std::size_t to =
            (toSize(part.top + row) * toSize(picture.width()) + toSize(part.left))
            * domain::bytesPerPixel;
        std::ranges::copy(from, view.bytes().subspan(to, rowBytes).begin());
    }
    return view;
}

} // namespace

std::optional<domain::Layer> filledLayer(const domain::Document &picture,
    const domain::Layer &layer, int x, int y, domain::Rgba color, double opacity, int tolerance,
    const domain::Selection *inside)
{
    const PixelRect whole {
        .left = 0, .top = 0, .right = picture.width(), .bottom = picture.height()};
    if (!layer.visible || x < 0 || y < 0 || x >= whole.right || y >= whole.bottom) {
        return std::nullopt;
    }
    if (inside != nullptr && inside->at(x, y) == 0) {
        return std::nullopt;
    }
    color.a = 255;
    const auto patch = domain::fillPatch(layerInPicture(layer, whole), x, y, color, tolerance);
    if (!patch.has_value()) {
        return std::nullopt;
    }
    domain::Layer filled = domain::grownTo(layer, domain::roomFor(layer, whole));
    const PixelRect box = PixelRect {.left = patch->left,
        .top = patch->top,
        .right = patch->left + patch->pixels.width(),
        .bottom = patch->top + patch->pixels.height()}
                              .translated(-filled.offsetX, -filled.offsetY);
    RgbaImage under = filled.pixels.region(box);
    const RgbaImage was = under;
    const std::size_t rowBytes = toSize(box.width()) * domain::bytesPerPixel;
    for (int row = 0; row < box.height(); ++row) {
        const std::size_t at = toSize(row) * rowBytes;
        domain::blendRow(domain::BlendMode::Normal, opacity,
            patch->pixels.bytes().subspan(at, rowBytes), under.bytes().subspan(at, rowBytes));
    }
    if (inside != nullptr) {
        inside->keepInside(under, was, patch->left, patch->top);
    }
    filled.pixels = filled.pixels.patched(under, box.left, box.top);
    return filled;
}

} // namespace click::application
