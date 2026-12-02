#pragma once

#include "domain/blend_mode.h"
#include "domain/pixel_rect.h"
#include "domain/tiled_image.h"

#include <string>

namespace click::domain {

// Uma folha de pixels da pilha. A imagem pode ser menor ou maior que a
// figura: offsetX e offsetY dizem onde fica o canto de cima à esquerda dela.
struct Layer {
    int id = 0;
    std::string name;
    TiledImage pixels;
    int offsetX = 0;
    int offsetY = 0;
    bool visible = true;
    // de 0 (invisível) a 1 (opaca)
    double opacity = 1;
    BlendMode blend = BlendMode::Normal;

    // Onde a camada fica na figura.
    [[nodiscard]] PixelRect bounds() const noexcept
    {
        return {.left = offsetX,
            .top = offsetY,
            .right = offsetX + pixels.width(),
            .bottom = offsetY + pixels.height()};
    }
};

} // namespace click::domain
