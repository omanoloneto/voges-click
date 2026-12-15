#include "application/image_commands.h"

#include "domain/picture_limits.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>
#include <vector>

namespace click::application {

namespace {

using domain::Layer;

// Cada camada refeita por change, ao mesmo tempo, pelas workers.
std::vector<Layer> remade(const std::vector<Layer> &layers, Workers &workers,
    const std::function<Layer(const Layer &)> &change)
{
    std::vector<Layer> out = layers;
    workers.run(layers.size(), [&](std::size_t index) { out[index] = change(layers[index]); });
    return out;
}

} // namespace

bool resizePicture(PictureHistory &history, Workers &workers, int width, int height, bool stretch)
{
    const domain::Document &picture = history.picture();
    if (!domain::isValidPictureSize(width, height)
        || (width == picture.width() && height == picture.height())) {
        return false;
    }
    if (!stretch) {
        history.commit(domain::Document(width, height, picture.layers()));
        return true;
    }
    const double sx = static_cast<double>(width) / picture.width();
    const double sy = static_cast<double>(height) / picture.height();
    std::vector<Layer> layers = remade(picture.layers(), workers, [sx, sy](const Layer &layer) {
        Layer stretched = layer;
        const int w = std::clamp(
            static_cast<int>(std::lround(layer.pixels.width() * sx)), 1, domain::maxPictureSide);
        const int h = std::clamp(
            static_cast<int>(std::lround(layer.pixels.height() * sy)), 1, domain::maxPictureSide);
        stretched.pixels =
            domain::TiledImage::fromImage(domain::scaled(layer.pixels.toImage(), w, h));
        stretched.offsetX = static_cast<int>(std::lround(layer.offsetX * sx));
        stretched.offsetY = static_cast<int>(std::lround(layer.offsetY * sy));
        return stretched;
    });
    history.commit(domain::Document(width, height, std::move(layers)));
    return true;
}

bool turnPicture(PictureHistory &history, Workers &workers, domain::Turn turn)
{
    const domain::Document &picture = history.picture();
    const int width = picture.width();
    const int height = picture.height();
    const bool sideways = turn == domain::Turn::Left || turn == domain::Turn::Right;
    std::vector<Layer> layers =
        remade(picture.layers(), workers, [turn, width, height](const Layer &layer) {
            Layer moved = layer;
            moved.pixels =
                domain::TiledImage::fromImage(domain::turned(layer.pixels.toImage(), turn));
            const domain::PixelRect bounds = layer.bounds();
            // o canto de cima à esquerda da camada depois da volta, como no 1.x
            switch (turn) {
            case domain::Turn::Right:
                moved.offsetX = height - bounds.bottom;
                moved.offsetY = bounds.left;
                break;
            case domain::Turn::Left:
                moved.offsetX = bounds.top;
                moved.offsetY = width - bounds.right;
                break;
            case domain::Turn::FlipHorizontal:
                moved.offsetX = width - bounds.right;
                break;
            case domain::Turn::FlipVertical:
                moved.offsetY = height - bounds.bottom;
                break;
            }
            return moved;
        });
    history.commit(
        domain::Document(sideways ? height : width, sideways ? width : height, std::move(layers)));
    return true;
}

} // namespace click::application
