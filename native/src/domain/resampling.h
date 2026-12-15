#pragma once

#include "domain/geometry.h"
#include "domain/pixel_rect.h"
#include "domain/rgba_image.h"

#include <cstdint>
#include <optional>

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

// O inverso de matrix; vazio quando ela achata tudo numa linha.
[[nodiscard]] std::optional<Affine> inverted(const Affine &matrix) noexcept;

// Pinta piece levada por matrix (de pixels da peça a pixels da figura) por cima de pixels, que
// guardam a parte da figura que começa em (left, top), só dentro de area. smooth mistura os quatro
// pixels vizinhos da peça; sem ele, vale o mais perto, que é o mesmo pixel quando ela só andou.
void drawTransformed(RgbaImage &pixels, int left, int top, const PixelRect &area,
    const RgbaImage &piece, const Affine &matrix, bool smooth);

} // namespace click::domain
