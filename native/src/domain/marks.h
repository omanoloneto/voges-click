#pragma once

#include "domain/color.h"
#include "domain/geometry.h"
#include "domain/pixel_rect.h"
#include "domain/rgba_image.h"

#include <cstdint>

namespace click::domain {

enum class ShapeKind : std::uint8_t {
    Line,
    Rectangle,
    Ellipse,
};

// Uma linha, um retângulo ou uma elipse de start a end, com a borda de width pixels ou cheio, a
// borda suave de um pixel. A linha tem as pontas redondas; o retângulo, os cantos em quina.
struct ShapeMark {
    ShapeKind kind = ShapeKind::Line;
    // o alfa é a força da forma inteira
    Rgba color;
    double width = 1;
    // a linha nunca é cheia
    bool filled = false;
    Point start;
    Point end;

    [[nodiscard]] bool isEmpty() const noexcept { return start == end; }
    // Tudo o que a forma pode alcançar.
    [[nodiscard]] PixelRect bounds() const noexcept;
    // Pinta a forma sobre pixels, que guardam a parte da figura que começa em (left, top), só
    // dentro de area (em pixels da figura).
    void paint(RgbaImage &pixels, int left, int top, const PixelRect &area) const;
};

// Um degradê de from, no começo da arrastada, a to, no fim, sobre a área toda: antes do começo é
// from, depois do fim é to.
struct GradientMark {
    Rgba from;
    Rgba to;
    Point start;
    Point end;
    PixelRect area;

    [[nodiscard]] bool isEmpty() const noexcept { return start == end; }
    [[nodiscard]] PixelRect bounds() const noexcept { return area; }
    void paint(RgbaImage &pixels, int left, int top, const PixelRect &clip) const;
};

// O ponto de uma forma no meio de um pixel quando a borda é ímpar e na quina quando é par: assim
// a borda cai em pixels inteiros, como no 1.x.
[[nodiscard]] Point snapped(Point point, double width) noexcept;

// Com Shift: a linha em passos de 45° e o retângulo e a elipse com os lados iguais.
[[nodiscard]] Point constrained(Point start, Point end, ShapeKind kind) noexcept;

} // namespace click::domain
