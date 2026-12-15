#pragma once

#include "domain/layer.h"
#include "domain/picture_limits.h"
#include "domain/pixel_rect.h"

namespace click::domain {

// A área que a camada passa a ocupar para receber tinta em qualquer lugar da figura: a dela mais
// a da figura. Uma camada que assim passaria do tamanho máximo fica só com a parte dentro dela.
[[nodiscard]] inline PixelRect roomFor(const Layer &layer, const PixelRect &picture)
{
    const PixelRect both = layer.bounds().united(picture);
    if (!isValidPictureSize(both.width(), both.height())) {
        return picture;
    }
    return both;
}

// A camada aberta ou cortada para ocupar room, com os pixels no mesmo lugar da figura.
[[nodiscard]] inline Layer grownTo(Layer layer, const PixelRect &room)
{
    layer.pixels = layer.pixels.resized(room.translated(-layer.offsetX, -layer.offsetY));
    layer.offsetX = room.left;
    layer.offsetY = room.top;
    return layer;
}

} // namespace click::domain
