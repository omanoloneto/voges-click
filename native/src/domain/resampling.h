#pragma once

#include "domain/rgba_image.h"

#include <cstdint>

namespace click::domain {

enum class Turn : std::uint8_t {
    // um quarto de volta no sentido anti-horário
    Left,
    // um quarto de volta no sentido horário
    Right,
    FlipHorizontal,
    FlipVertical,
};

// image esticada até width × height: ao aumentar, cada pixel mistura os quatro vizinhos; ao
// diminuir, a média de todos os que caem nele, como o filtro médio do Skia no 1.x. As contas são
// pré-multiplicadas, para a cor de um pixel transparente não manchar a borda.
[[nodiscard]] RgbaImage scaled(const RgbaImage &image, int width, int height);

// image girada ou espelhada, pixel por pixel, sem perder nada.
[[nodiscard]] RgbaImage turned(const RgbaImage &image, Turn turn);

} // namespace click::domain
