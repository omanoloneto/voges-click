#pragma once

#include "domain/color.h"
#include "domain/pixel_rect.h"
#include "domain/rgba_image.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace click::domain {

// Quanto cada canal pode se afastar da cor clicada e ainda ser preenchido: alto
// o bastante para cobrir a borda suave de uma pincelada, baixo o bastante para
// não vazar entre as cores da paleta.
constexpr int fillTolerance = 64;

// Onde o preenchimento chega: um byte por pixel da imagem (1 dentro, 0 fora) e a caixa da área.
struct FillArea {
    std::vector<std::uint8_t> mask;
    PixelRect bounds;
};

// O que o balde pinta: a cor na área e transparente no resto, só no pedaço da imagem que a contém.
struct FillPatch {
    RgbaImage pixels;
    int left = 0;
    int top = 0;
};

// A área ligada a (x, y), nas quatro direções, com cores a até tolerance da cor
// de (x, y). Vazio quando (x, y) fica fora da imagem.
[[nodiscard]] std::optional<FillArea> fillArea(
    const RgbaImage &image, int x, int y, int tolerance = fillTolerance);

// color precisa ser opaca: o pedaço é desenhado como está por cima da imagem.
[[nodiscard]] std::optional<FillPatch> fillPatch(
    const RgbaImage &image, int x, int y, Rgba color, int tolerance = fillTolerance);

} // namespace click::domain
