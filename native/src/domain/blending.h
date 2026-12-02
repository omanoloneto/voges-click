#pragma once

#include "domain/blend_mode.h"

#include <cstdint>
#include <span>

namespace click::domain {

// Mistura source sobre backdrop, no lugar, pixel a pixel. Os dois são RGBA de
// alfa reto e têm o mesmo tamanho; opacity, de 0 a 1, multiplica o alfa de source.
// As contas são as do W3C Compositing and Blending, as mesmas do Skia que
// desenha o 1.x; LinearDodge soma como o "plus" de lá, para a figura não mudar
// de uma versão para a outra.
void blendRow(BlendMode mode, double opacity, std::span<const std::uint8_t> source,
    std::span<std::uint8_t> backdrop);

} // namespace click::domain
