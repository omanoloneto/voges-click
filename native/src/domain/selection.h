#pragma once

#include "domain/geometry.h"
#include "domain/pixel_rect.h"
#include "domain/rgba_image.h"

#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace click::domain {

// A parte escolhida da figura: quanto de cada pixel está dentro, de 0 a 255, com a borda suave
// das elipses e dos laços. Só guarda a caixa que tem algo dentro; nunca é vazia.
class Selection {
public:
    using Segment = std::pair<Point, Point>;

    // Vazias quando não pegam nenhum pixel da figura. O retângulo cai em pixels inteiros; a elipse
    // fica dentro de box; o polígono fecha sozinho, e onde ele se cruza vale o que dá voltas.
    [[nodiscard]] static std::optional<Selection> rectangle(
        int pictureWidth, int pictureHeight, const PixelRect &box);
    [[nodiscard]] static std::optional<Selection> ellipse(
        int pictureWidth, int pictureHeight, const PixelRect &box);
    [[nodiscard]] static std::optional<Selection> polygon(
        int pictureWidth, int pictureHeight, std::span<const Point> points);
    [[nodiscard]] static Selection all(int pictureWidth, int pictureHeight);

    [[nodiscard]] Selection united(const Selection &other) const;
    // Vazia quando other cobre tudo.
    [[nodiscard]] std::optional<Selection> without(const Selection &other) const;
    [[nodiscard]] std::optional<Selection> inverted() const;
    // A seleção levada por matrix junto com o que foi transformado; vazia se sair da figura.
    [[nodiscard]] std::optional<Selection> transformed(const Affine &matrix) const;

    [[nodiscard]] const PixelRect &bounds() const noexcept { return m_bounds; }
    [[nodiscard]] int pictureWidth() const noexcept { return m_pictureWidth; }
    [[nodiscard]] int pictureHeight() const noexcept { return m_pictureHeight; }
    // Quanto do pixel (x, y) está dentro; 0 fora da caixa.
    [[nodiscard]] std::uint8_t at(int x, int y) const noexcept;

    // painted com o que fica fora da seleção voltando a ser before: os dois guardam a parte da
    // figura que começa em (left, top) e têm o mesmo tamanho.
    void keepInside(RgbaImage &painted, const RgbaImage &before, int left, int top) const;

    // Os lados dos pixels entre o que está mais dentro que fora e o resto, em pixels da figura,
    // para desenhar a borda da seleção.
    [[nodiscard]] std::vector<Segment> outline() const;

private:
    Selection(
        int pictureWidth, int pictureHeight, PixelRect bounds, std::vector<std::uint8_t> mask);

    // A mesma seleção na menor caixa com algo dentro; vazia se não há nada.
    [[nodiscard]] static std::optional<Selection> trimmed(int pictureWidth, int pictureHeight,
        const PixelRect &bounds, std::vector<std::uint8_t> mask);

    int m_pictureWidth;
    int m_pictureHeight;
    PixelRect m_bounds;
    std::vector<std::uint8_t> m_mask;
};

} // namespace click::domain
