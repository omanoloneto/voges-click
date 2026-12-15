#pragma once

#include "domain/color.h"
#include "domain/geometry.h"
#include "domain/pixel_rect.h"
#include "domain/rgba_image.h"

#include <cstdint>
#include <vector>

namespace click::domain {

enum class PenKind : std::uint8_t {
    // bordas duras, sem suavizar
    Pencil,
    // redondo, tão macio quanto a dureza manda
    Brush,
    // um pincel que tira tinta em vez de pôr
    Eraser,
};

struct Pen {
    PenKind kind = PenKind::Brush;
    // o alfa é a força do traço inteiro
    Rgba color;
    double width = 1;
    // de 0 (todo borrado) a 1 (borda nítida); o lápis é sempre 1
    double hardness = 1;
};

// Um traço de uma arrastada: o caminho todo, com pontas e cantos redondos,
// borrado de uma vez quando o pincel é macio. Onde o caminho passa duas vezes
// a tinta não se acumula. Em pixels da figura. A pressão, de 0 a 1, multiplica
// a largura e a força da tinta em cada ponto; entre dois pontos, ela muda aos poucos.
class PenStroke {
public:
    PenStroke(const Pen &pen, Point start, double pressure = 1);

    // Leva o traço até point. Devolve a área que pode ter mudado; vazia se o ponto é o último.
    PixelRect add(Point point, double pressure = 1);

    // Tudo o que o traço pode alcançar.
    [[nodiscard]] PixelRect bounds() const noexcept;

    // Pinta o traço sobre pixels, que guardam a parte da figura que começa em
    // (left, top), só dentro de area (em pixels da figura).
    void paint(RgbaImage &pixels, int left, int top, const PixelRect &area) const;

private:
    // A cobertura do caminho, antes de borrar, de 0 a 1, nas células de grid
    // de uma grade em que cada célula cobre scale × scale pixels da figura.
    void coverInto(std::vector<float> &mask, const PixelRect &grid, int scale) const;
    [[nodiscard]] int scale() const noexcept;
    [[nodiscard]] double blurSigma() const noexcept;
    [[nodiscard]] double spread() const noexcept;
    [[nodiscard]] PixelRect around(double left, double top, double right, double bottom) const;

    Pen m_pen;
    std::vector<Point> m_points;
    std::vector<double> m_pressures;
    Rect m_box;
};

} // namespace click::domain
