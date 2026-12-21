#pragma once

#include "domain/color.h"
#include "domain/pixel_rect.h"
#include "domain/rgba_image.h"

#include <array>

namespace click::domain {

// Matriz de cor 5 × 4, linha a linha: cada canal de saída é a soma dos quatro
// de entrada com seus pesos mais um deslocamento (em passos de 0 a 255).
using ColorMatrix = std::array<double, 20>;

inline constexpr ColorMatrix identityMatrix {
    1,
    0,
    0,
    0,
    0, //
    0,
    1,
    0,
    0,
    0, //
    0,
    0,
    1,
    0,
    0, //
    0,
    0,
    0,
    1,
    0, //
};

inline constexpr ColorMatrix invertMatrix {
    -1,
    0,
    0,
    0,
    255, //
    0,
    -1,
    0,
    0,
    255, //
    0,
    0,
    -1,
    0,
    255, //
    0,
    0,
    0,
    1,
    0, //
};

// amount de -1 (preto) a 1 (branco).
[[nodiscard]] ColorMatrix brightnessMatrix(double amount);

// amount de -1 (cinza chapado) a 1 (o dobro do contraste).
[[nodiscard]] ColorMatrix contrastMatrix(double amount);

// amount de -1 (tons de cinza) a 1 (o dobro da saturação).
[[nodiscard]] ColorMatrix saturationMatrix(double amount);

// Gira todos os matizes em degrees ao redor do círculo de cores.
[[nodiscard]] ColorMatrix hueMatrix(double degrees);

// A matriz que faz first e depois second.
[[nodiscard]] ColorMatrix combine(const ColorMatrix &first, const ColorMatrix &second);

struct Adjustment {
    double brightness = 0;
    double contrast = 0;
    double saturation = 0;
    double hue = 0;
};

// Matiz, saturação, contraste e brilho, nessa ordem.
[[nodiscard]] ColorMatrix adjustmentMatrix(const Adjustment &adjustment);

// A cor depois da matriz, arredondada e presa entre 0 e 255.
[[nodiscard]] Rgba applyColorMatrix(const ColorMatrix &matrix, Rgba color);

// A parte do tile dentro de area, sem tocar na cor guardada em pixels invisíveis.
void adjustColors(RgbaImage &tile, const PixelRect &area, const ColorMatrix &matrix);

} // namespace click::domain
