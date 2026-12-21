#pragma once

#include "domain/color.h"
#include "domain/pixel_rect.h"
#include "domain/rgba_image.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace click::domain {

// Um quadrado de tileSize × tileSize dos pixels de uma camada. Nunca muda depois de criado.
using Tile = RgbaImage;

// Os pixels de uma camada cortados em tiles: uma edição refaz só os tiles que
// toca e divide os outros com os passos anteriores do histórico. Tile que
// falta é transparente. Nunca muda no lugar: toda edição devolve outra imagem.
class TiledImage {
public:
    // Diz se o remendo difere do que havia dentro de area (em pixels da imagem).
    using Changes = std::function<bool(const PixelRect &area)>;

    // Recebe um tile, a parte de uma área pedida que ele guarda (em pixels da
    // imagem) e onde o canto de cima à esquerda dele fica na imagem.
    using TileVisitor =
        std::function<void(const Tile &tile, const PixelRect &part, int tileLeft, int tileTop)>;

    // Nada pintado ainda: não ocupa memória, seja qual for o tamanho.
    [[nodiscard]] static TiledImage transparent(int width, int height);

    // Uma cor só. Tiles iguais são um único tile.
    [[nodiscard]] static TiledImage filled(int width, int height, Rgba color);

    // Cópias idênticas na mesma imagem dividem o mesmo tile.
    [[nodiscard]] static TiledImage fromImage(const RgbaImage &image);

    // Lê sem reter o buffer. São height linhas de stride bytes, cada uma
    // começando com width pixels RGBA de alfa reto.
    [[nodiscard]] static TiledImage fromRgba(
        int width, int height, std::span<const std::uint8_t> pixels, std::size_t stride);

    [[nodiscard]] int width() const noexcept { return m_width; }
    [[nodiscard]] int height() const noexcept { return m_height; }

    // Os tiles que existem, linha a linha; o mesmo tile pode aparecer mais de uma vez.
    [[nodiscard]] std::vector<const Tile *> tiles() const;

    using SharedTile = std::shared_ptr<const Tile>;

    // Um tile e onde o canto de cima à esquerda dele fica na imagem; pode ficar
    // à esquerda ou acima dela, e o que passa da imagem é transparente. Quem
    // guarda tile mantém os pixels vivos depois que a imagem some.
    struct PlacedTile {
        int left = 0;
        int top = 0;
        SharedTile tile;
    };
    [[nodiscard]] std::vector<PlacedTile> placedTiles() const;

    // A mesma grade com os tiles indicados trocados. Posições vindas de placedTiles().
    [[nodiscard]] TiledImage withTiles(std::span<const PlacedTile> replacements) const;

    // A imagem com patch em (x, y) no lugar do que havia ali; o que sobra para
    // fora é ignorado. Com changes, os tiles que ele diz não mudarem ficam como estão.
    [[nodiscard]] TiledImage patched(
        const RgbaImage &patch, int x, int y, const Changes &changes = {}) const;

    // A imagem que ocupa bounds desta, medido nos pixels desta: corta ou abre
    // espaço transparente. Os tiles que continuam inteiros são os mesmos.
    [[nodiscard]] TiledImage resized(const PixelRect &bounds) const;

    // Passa por cada tile que existe e toca area, sem copiar nada; area precisa caber na imagem.
    void visitTiles(const PixelRect &area, const TileVisitor &visit) const;

    // (x, y) precisa estar dentro da imagem.
    [[nodiscard]] Rgba pixel(int x, int y) const;

    // Cópia de area numa peça só; area precisa caber na imagem.
    [[nodiscard]] RgbaImage region(const PixelRect &area) const;
    [[nodiscard]] RgbaImage toImage() const;

    // Onde esta imagem pode diferir de earlier, em pixels desta: os tiles que
    // não são os mesmos objetos. Vazio quando as duas guardam os mesmos tiles.
    // De tamanho ou grade diferente, a imagem toda.
    [[nodiscard]] std::optional<PixelRect> changedSince(const TiledImage &earlier) const;

    // A menor caixa com todo pixel que não é totalmente transparente.
    [[nodiscard]] std::optional<PixelRect> opaqueBounds() const;

private:
    TiledImage(int width, int height, int startX, int startY);

    [[nodiscard]] int rows() const noexcept;
    [[nodiscard]] PixelRect bounds() const noexcept;
    [[nodiscard]] std::size_t cellIndex(int column, int row) const noexcept;
    [[nodiscard]] const SharedTile &tileAt(int column, int row) const noexcept;
    // Onde o tile da célula começa na imagem; pode ficar à esquerda ou acima dela.
    [[nodiscard]] int tileLeft(int column) const noexcept;
    [[nodiscard]] int tileTop(int row) const noexcept;
    // A parte da imagem que a célula guarda.
    [[nodiscard]] PixelRect areaAt(int column, int row) const noexcept;

    int m_width;
    int m_height;
    // Onde começa o primeiro tile, zero ou menos: os tiles ficam onde estão na
    // camada quando a imagem cresce para a esquerda ou para cima.
    int m_startX;
    int m_startY;
    int m_columns;
    std::vector<SharedTile> m_tiles;
};

} // namespace click::domain
