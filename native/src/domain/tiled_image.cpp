#include "domain/tiled_image.h"

#include "domain/numeric.h"
#include "domain/opaque_bounds.h"
#include "domain/picture_limits.h"

#include <algorithm>
#include <cassert>
#include <cstring>
#include <map>
#include <set>
#include <utility>

namespace click::domain {

namespace {

const std::shared_ptr<const Tile> noTile;

int cellCount(int length, int start)
{
    return (length - start + tileSize - 1) / tileSize;
}

// O começo da grade, zero ou menos, para que position caia na borda de um tile.
int startOf(int position)
{
    const int rest = ((position % tileSize) + tileSize) % tileSize;
    return rest == 0 ? 0 : rest - tileSize;
}

bool isTransparent(const Tile &tile)
{
    const auto bytes = tile.bytes();
    for (std::size_t at = 3; at < bytes.size(); at += bytesPerPixel) {
        if (bytes[at] != 0) {
            return false;
        }
    }
    return true;
}

struct PixelRows {
    std::span<const std::uint8_t> bytes;
    std::size_t stride;
};

PixelRows rowsOf(const RgbaImage &image)
{
    return {.bytes = image.bytes(), .stride = toSize(image.width()) * bytesPerPixel};
}

// Copia area de source para target, cada um com seu canto de origem na imagem.
void copyArea(PixelRows source, int sourceLeft, int sourceTop, RgbaImage &target, int targetLeft,
    int targetTop, const PixelRect &area)
{
    const std::size_t rowBytes = toSize(area.width()) * bytesPerPixel;
    for (int y = area.top; y < area.bottom; ++y) {
        const std::size_t from =
            toSize(y - sourceTop) * source.stride + toSize(area.left - sourceLeft) * bytesPerPixel;
        const std::size_t to =
            (toSize(y - targetTop) * toSize(target.width()) + toSize(area.left - targetLeft))
            * bytesPerPixel;
        std::ranges::copy(source.bytes.subspan(from, rowBytes), target.bytes().subspan(to).begin());
    }
}

// Tile sem nada para ver não é guardado: apagar uma área devolve a memória dela.
std::shared_ptr<const Tile> finished(Tile &&tile)
{
    if (isTransparent(tile)) {
        return nullptr;
    }
    return std::make_shared<const Tile>(std::move(tile));
}

} // namespace

TiledImage::TiledImage(int width, int height, int startX, int startY)
    : m_width(width)
    , m_height(height)
    , m_startX(startX)
    , m_startY(startY)
    , m_columns(cellCount(width, startX))
{
    assert(isValidPictureSize(width, height));
    assert(startX <= 0 && startX > -tileSize && startY <= 0 && startY > -tileSize);
    m_tiles.resize(toSize(m_columns) * toSize(cellCount(height, startY)));
}

TiledImage TiledImage::transparent(int width, int height)
{
    return {width, height, 0, 0};
}

TiledImage TiledImage::filled(int width, int height, Rgba color)
{
    TiledImage image(width, height, 0, 0);
    if (color.a == 0) {
        return image;
    }
    // os tiles do miolo são iguais; os da última coluna e da última linha têm o seu tamanho
    std::map<std::pair<int, int>, SharedTile> shared;
    for (int row = 0; row < image.rows(); ++row) {
        for (int column = 0; column < image.m_columns; ++column) {
            const PixelRect area = image.areaAt(column, row);
            SharedTile &tile = shared[{area.width(), area.height()}];
            if (tile == nullptr) {
                Tile fresh(tileSize, tileSize);
                for (int y = 0; y < area.height(); ++y) {
                    for (int x = 0; x < area.width(); ++x) {
                        fresh.setPixel(x, y, color);
                    }
                }
                tile = std::make_shared<const Tile>(std::move(fresh));
            }
            image.m_tiles[image.cellIndex(column, row)] = tile;
        }
    }
    return image;
}

TiledImage TiledImage::fromImage(const RgbaImage &image)
{
    const PixelRows rows = rowsOf(image);
    return fromRgba(image.width(), image.height(), rows.bytes, rows.stride);
}

TiledImage TiledImage::fromRgba(
    int width, int height, std::span<const std::uint8_t> pixels, std::size_t stride)
{
    TiledImage result(width, height, 0, 0);
    assert(stride >= toSize(width) * bytesPerPixel && pixels.size() / stride >= toSize(height));
    const PixelRows source {.bytes = pixels, .stride = stride};
    // A GPU já compartilha texturas por endereço. Procura cópias exatas só
    // ao importar a camada, sem manter índice ou comparar tiles ao pintar.
    const auto byPixels = [](const SharedTile &left, const SharedTile &right) {
        return std::memcmp(left->bytes().data(), right->bytes().data(), left->bytes().size()) < 0;
    };
    std::set<SharedTile, decltype(byPixels)> distinct;
    for (int row = 0; row < result.rows(); ++row) {
        for (int column = 0; column < result.m_columns; ++column) {
            const PixelRect area = result.areaAt(column, row);
            Tile tile(tileSize, tileSize);
            copyArea(source, 0, 0, tile, area.left, area.top, area);
            if (SharedTile ready = finished(std::move(tile)); ready != nullptr) {
                result.m_tiles[result.cellIndex(column, row)] =
                    *distinct.insert(std::move(ready)).first;
            }
        }
    }
    return result;
}

std::vector<const Tile *> TiledImage::tiles() const
{
    std::vector<const Tile *> found;
    for (const SharedTile &tile : m_tiles) {
        if (tile != nullptr) {
            found.push_back(tile.get());
        }
    }
    return found;
}

std::vector<TiledImage::PlacedTile> TiledImage::placedTiles() const
{
    std::vector<PlacedTile> placed;
    for (int row = 0; row < rows(); ++row) {
        for (int column = 0; column < m_columns; ++column) {
            if (const SharedTile &tile = tileAt(column, row); tile != nullptr) {
                placed.push_back({.left = tileLeft(column), .top = tileTop(row), .tile = tile});
            }
        }
    }
    return placed;
}

TiledImage TiledImage::withTiles(std::span<const PlacedTile> replacements) const
{
    TiledImage next(*this);
    for (const auto &placed : replacements) {
        const int column = (placed.left - m_startX) / tileSize;
        const int row = (placed.top - m_startY) / tileSize;
        assert(placed.left == tileLeft(column) && placed.top == tileTop(row));
        assert(tileAt(column, row) != nullptr);
        assert(placed.tile != nullptr && placed.tile->width() == tileSize
            && placed.tile->height() == tileSize);
        next.m_tiles[cellIndex(column, row)] = placed.tile;
    }
    return next;
}

TiledImage TiledImage::patched(const RgbaImage &patch, int x, int y, const Changes &changes) const
{
    TiledImage next(*this);
    const PixelRect placed =
        PixelRect {.left = x, .top = y, .right = x + patch.width(), .bottom = y + patch.height()}
            .intersected(bounds());
    if (placed.isEmpty()) {
        return next;
    }
    for (int row = 0; row < rows(); ++row) {
        for (int column = 0; column < m_columns; ++column) {
            const PixelRect area = areaAt(column, row);
            const PixelRect covered = placed.intersected(area);
            if (covered.isEmpty() || (changes && !changes(area))) {
                continue;
            }
            const SharedTile &old = tileAt(column, row);
            Tile tile = old == nullptr ? Tile(tileSize, tileSize) : Tile(*old);
            copyArea(rowsOf(patch), x, y, tile, tileLeft(column), tileTop(row), covered);
            next.m_tiles[cellIndex(column, row)] = finished(std::move(tile));
        }
    }
    return next;
}

TiledImage TiledImage::resized(const PixelRect &newBounds) const
{
    const int startX = startOf(m_startX - newBounds.left);
    const int startY = startOf(m_startY - newBounds.top);
    // quantas células a grade antiga anda dentro da nova
    const int shiftX = (m_startX - newBounds.left - startX) / tileSize;
    const int shiftY = (m_startY - newBounds.top - startY) / tileSize;
    TiledImage next(newBounds.width(), newBounds.height(), startX, startY);

    for (int row = 0; row < next.rows(); ++row) {
        for (int column = 0; column < next.m_columns; ++column) {
            const int oldColumn = column - shiftX;
            const int oldRow = row - shiftY;
            const SharedTile &old = tileAt(oldColumn, oldRow);
            if (old == nullptr) {
                continue;
            }
            // o que o tile antigo guarda, nos pixels da imagem nova
            const PixelRect kept =
                areaAt(oldColumn, oldRow).translated(-newBounds.left, -newBounds.top);
            const PixelRect visible = kept.intersected(next.bounds());
            if (visible.isEmpty()) {
                continue;
            }
            if (visible == kept) {
                next.m_tiles[next.cellIndex(column, row)] = old;
                continue;
            }
            // cortado ao meio: o pedaço que saiu não pode voltar se a imagem crescer de novo
            Tile tile(tileSize, tileSize);
            copyArea(rowsOf(*old), next.tileLeft(column), next.tileTop(row), tile,
                next.tileLeft(column), next.tileTop(row), visible);
            next.m_tiles[next.cellIndex(column, row)] = finished(std::move(tile));
        }
    }
    return next;
}

Rgba TiledImage::pixel(int x, int y) const
{
    assert(bounds().contains({.left = x, .top = y, .right = x + 1, .bottom = y + 1}));
    const int column = (x - m_startX) / tileSize;
    const int row = (y - m_startY) / tileSize;
    const SharedTile &tile = tileAt(column, row);
    return tile == nullptr ? Rgba {} : tile->pixel(x - tileLeft(column), y - tileTop(row));
}

void TiledImage::visitTiles(const PixelRect &area, const TileVisitor &visit) const
{
    assert(!area.isEmpty() && bounds().contains(area));
    const int firstColumn = (area.left - m_startX) / tileSize;
    const int lastColumn = (area.right - 1 - m_startX) / tileSize;
    const int firstRow = (area.top - m_startY) / tileSize;
    const int lastRow = (area.bottom - 1 - m_startY) / tileSize;
    for (int row = firstRow; row <= lastRow; ++row) {
        for (int column = firstColumn; column <= lastColumn; ++column) {
            const SharedTile &tile = tileAt(column, row);
            if (tile != nullptr) {
                visit(*tile, areaAt(column, row).intersected(area), tileLeft(column), tileTop(row));
            }
        }
    }
}

RgbaImage TiledImage::region(const PixelRect &area) const
{
    RgbaImage image(area.width(), area.height());
    visitTiles(
        area, [&image, &area](const Tile &tile, const PixelRect &part, int tileLeft, int tileTop) {
            copyArea(rowsOf(tile), tileLeft, tileTop, image, area.left, area.top, part);
        });
    return image;
}

RgbaImage TiledImage::toImage() const
{
    return region(bounds());
}

std::optional<PixelRect> TiledImage::changedSince(const TiledImage &earlier) const
{
    if (m_width != earlier.m_width || m_height != earlier.m_height || m_startX != earlier.m_startX
        || m_startY != earlier.m_startY) {
        return bounds();
    }
    std::optional<PixelRect> changed;
    for (int row = 0; row < rows(); ++row) {
        for (int column = 0; column < m_columns; ++column) {
            if (tileAt(column, row) == earlier.tileAt(column, row)) {
                continue;
            }
            const PixelRect area = areaAt(column, row);
            changed = changed.has_value() ? changed->united(area) : area;
        }
    }
    return changed;
}

std::optional<PixelRect> TiledImage::opaqueBounds() const
{
    std::optional<PixelRect> box;
    for (int row = 0; row < rows(); ++row) {
        for (int column = 0; column < m_columns; ++column) {
            const SharedTile &tile = tileAt(column, row);
            // tile todo dentro da caixa já achada não tem como aumentá-la
            if (tile == nullptr || (box.has_value() && box->contains(areaAt(column, row)))) {
                continue;
            }
            const auto found = click::domain::opaqueBounds(*tile);
            if (!found.has_value()) {
                continue;
            }
            const PixelRect inside = found->translated(tileLeft(column), tileTop(row));
            box = box.has_value() ? box->united(inside) : inside;
        }
    }
    return box;
}

int TiledImage::rows() const noexcept
{
    return toInt(m_tiles.size()) / m_columns;
}

PixelRect TiledImage::bounds() const noexcept
{
    return {.left = 0, .top = 0, .right = m_width, .bottom = m_height};
}

std::size_t TiledImage::cellIndex(int column, int row) const noexcept
{
    return toSize(row) * toSize(m_columns) + toSize(column);
}

const TiledImage::SharedTile &TiledImage::tileAt(int column, int row) const noexcept
{
    if (column < 0 || row < 0 || column >= m_columns || row >= rows()) {
        return noTile;
    }
    return m_tiles[cellIndex(column, row)];
}

int TiledImage::tileLeft(int column) const noexcept
{
    return m_startX + column * tileSize;
}

int TiledImage::tileTop(int row) const noexcept
{
    return m_startY + row * tileSize;
}

PixelRect TiledImage::areaAt(int column, int row) const noexcept
{
    return PixelRect {.left = tileLeft(column),
        .top = tileTop(row),
        .right = tileLeft(column) + tileSize,
        .bottom = tileTop(row) + tileSize}
        .intersected(bounds());
}

} // namespace click::domain
