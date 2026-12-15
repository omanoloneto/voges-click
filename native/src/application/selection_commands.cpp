#include "application/selection_commands.h"

#include "application/layer_commands.h"
#include "application/tile_painting.h"
#include "domain/layer_room.h"
#include "domain/numeric.h"
#include "domain/picture_limits.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace click::application {

namespace {

using domain::PixelRect;

bool cover(
    PictureHistory &history, Workers &workers, domain::Rgba color, const domain::Selection *inside)
{
    const domain::Layer &active = history.activeLayer();
    if (!active.visible) {
        return false;
    }
    const domain::Document &picture = history.picture();
    const PixelRect whole {
        .left = 0, .top = 0, .right = picture.width(), .bottom = picture.height()};
    const domain::Layer before = domain::grownTo(active, domain::roomFor(active, whole));
    domain::Layer live = before;
    // pinta por cima, como o drawPaint do 1.x; transparente apaga
    repaint(
        before, live, whole, workers,
        [color](domain::RgbaImage &pixels, int, int, const PixelRect &) {
            const auto bytes = pixels.bytes();
            for (std::size_t at = 0; at < bytes.size(); at += domain::bytesPerPixel) {
                bytes[at] = color.r;
                bytes[at + 1] = color.g;
                bytes[at + 2] = color.b;
                bytes[at + 3] = color.a;
            }
        },
        inside);
    history.commit(picture.replacing(live));
    return true;
}

} // namespace

bool fillSelected(
    PictureHistory &history, Workers &workers, domain::Rgba color, const domain::Selection *inside)
{
    color.a = 255;
    return cover(history, workers, color, inside);
}

bool clearSelected(PictureHistory &history, Workers &workers, const domain::Selection &inside)
{
    return cover(history, workers, {}, &inside);
}

Piece selectedPiece(const PictureHistory &history, const domain::Selection *inside)
{
    const domain::Document &picture = history.picture();
    const PixelRect whole {
        .left = 0, .top = 0, .right = picture.width(), .bottom = picture.height()};
    const PixelRect area = inside == nullptr ? whole : inside->bounds().intersected(whole);
    const domain::Layer &layer = history.activeLayer();
    Piece piece {.pixels = domain::RgbaImage(area.width(), area.height()),
        .left = area.left,
        .top = area.top};
    const PixelRect part = layer.bounds().intersected(area);
    if (!part.isEmpty()) {
        const domain::RgbaImage pixels =
            layer.pixels.region(part.translated(-layer.offsetX, -layer.offsetY));
        for (int y = 0; y < part.height(); ++y) {
            for (int x = 0; x < part.width(); ++x) {
                piece.pixels.setPixel(
                    part.left - area.left + x, part.top - area.top + y, pixels.pixel(x, y));
            }
        }
    }
    if (inside != nullptr) {
        // o que fica fora da seleção volta a ser transparente
        inside->keepInside(piece.pixels,
            domain::RgbaImage(piece.pixels.width(), piece.pixels.height()), piece.left, piece.top);
    }
    return piece;
}

bool pasteAsLayer(PictureHistory &history, const Piece &piece, std::string_view name)
{
    if (piece.pixels.width() <= 0 || piece.pixels.height() <= 0) {
        return false;
    }
    domain::Layer layer {.id = history.newLayerId(),
        .name = std::string(name),
        .pixels = domain::TiledImage::fromImage(piece.pixels),
        .offsetX = piece.left,
        .offsetY = piece.top};
    std::vector<domain::Layer> layers = history.picture().layers();
    const int id = layer.id;
    layers.insert(layers.begin() + static_cast<std::ptrdiff_t>(history.activeLayerIndex()) + 1,
        std::move(layer));
    history.commit(history.picture().withLayers(std::move(layers)), std::nullopt, id);
    return true;
}

bool layerFromSelection(
    PictureHistory &history, const domain::Selection *inside, std::string_view name)
{
    if (inside == nullptr) {
        return duplicateLayer(history);
    }
    return pasteAsLayer(history, selectedPiece(history, inside), name);
}

bool cropTo(PictureHistory &history, const PixelRect &area)
{
    const domain::Document &picture = history.picture();
    const PixelRect whole {
        .left = 0, .top = 0, .right = picture.width(), .bottom = picture.height()};
    const PixelRect box = area.intersected(whole);
    if (box.isEmpty() || box == whole) {
        return false;
    }
    std::vector<domain::Layer> layers = picture.layers();
    for (domain::Layer &layer : layers) {
        layer.offsetX -= box.left;
        layer.offsetY -= box.top;
    }
    history.commit(domain::Document(box.width(), box.height(), std::move(layers)));
    return true;
}

} // namespace click::application
