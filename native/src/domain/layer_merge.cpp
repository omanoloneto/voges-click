#include "domain/layer_merge.h"

#include "domain/compositor.h"
#include "domain/picture_limits.h"

namespace click::domain {

namespace {

Layer movedBy(Layer layer, int dx, int dy)
{
    layer.offsetX += dx;
    layer.offsetY += dy;
    return layer;
}

} // namespace

Layer mergedDown(const Document &picture, const Layer &lower, const Layer &upper)
{
    PixelRect area = lower.bounds().united(upper.bounds());
    if (!isValidPictureSize(area.width(), area.height())) {
        area = {.left = 0, .top = 0, .right = picture.width(), .bottom = picture.height()};
    }
    // uma lower mostrada como está só muda embaixo da upper
    PixelRect changed;
    if (!lower.visible || lower.opacity < 1) {
        changed = area;
    } else if (upper.visible) {
        changed = upper.bounds().intersected(area);
    }

    Layer merged = lower;
    merged.pixels = lower.pixels.resized(area.translated(-lower.offsetX, -lower.offsetY));
    merged.offsetX = area.left;
    merged.offsetY = area.top;
    merged.opacity = 1;
    merged.visible = true;
    if (changed.isEmpty()) {
        return merged;
    }
    Layer below = movedBy(lower, -changed.left, -changed.top);
    below.blend = BlendMode::Normal;
    const Document both(changed.width(), changed.height(),
        {std::move(below), movedBy(upper, -changed.left, -changed.top)});
    merged.pixels =
        merged.pixels.patched(flattened(both), changed.left - area.left, changed.top - area.top);
    return merged;
}

Document flattenedDocument(const Document &picture)
{
    const Layer &bottom = picture.layers().front();
    return picture.withLayers({{.id = bottom.id,
        .name = bottom.name,
        .pixels = TiledImage::fromImage(flattened(picture))}});
}

} // namespace click::domain
