#include "application/floating_piece.h"

#include "application/selection_commands.h"
#include "application/tile_painting.h"
#include "domain/layer_room.h"
#include "domain/opaque_bounds.h"
#include "domain/picture_limits.h"
#include "domain/resampling.h"

#include <cmath>
#include <utility>

namespace click::application {

namespace {

using domain::PixelRect;

PixelRect wholePixels(const domain::Rect &rect)
{
    return {.left = static_cast<int>(std::floor(rect.left)),
        .top = static_cast<int>(std::floor(rect.top)),
        .right = static_cast<int>(std::ceil(rect.right)),
        .bottom = static_cast<int>(std::ceil(rect.bottom))};
}

domain::RgbaImage cut(const domain::RgbaImage &image, const PixelRect &part)
{
    domain::RgbaImage out(part.width(), part.height());
    for (int y = 0; y < part.height(); ++y) {
        for (int x = 0; x < part.width(); ++x) {
            out.setPixel(x, y, image.pixel(part.left + x, part.top + y));
        }
    }
    return out;
}

} // namespace

FloatingPiece::FloatingPiece(domain::RgbaImage piece, domain::Layer rest,
    domain::FreeTransform transform, int layerId, std::uint64_t revision)
    : m_piece(std::move(piece))
    , m_rest(std::move(rest))
    , m_transform(transform)
    , m_layerId(layerId)
    , m_revision(revision)
{
}

std::optional<FloatingPiece> FloatingPiece::lift(
    const PictureHistory &history, const domain::Selection *inside)
{
    const domain::Layer &layer = history.activeLayer();
    if (!layer.visible) {
        return std::nullopt;
    }
    const Piece taken = inside == nullptr
        ? Piece {.pixels = layer.pixels.toImage(), .left = layer.offsetX, .top = layer.offsetY}
        : selectedPiece(history, inside);
    domain::Layer rest = layer;
    if (inside == nullptr) {
        rest.pixels = domain::TiledImage::transparent(layer.pixels.width(), layer.pixels.height());
    } else {
        // a camada sem o que foi levantado, como o Delete faria
        PictureHistory scratch(history.picture());
        scratch.setActiveLayer(layer.id);
        SequentialWorkers workers;
        if (clearSelected(scratch, workers, *inside)) {
            rest = scratch.activeLayer();
        }
    }
    const auto part = domain::opaqueBounds(taken.pixels);
    if (!part.has_value()) {
        return std::nullopt;
    }
    const double left = taken.left + part->left;
    const double top = taken.top + part->top;
    domain::FreeTransform transform(
        {.left = left, .top = top, .right = left + part->width(), .bottom = top + part->height()});
    return FloatingPiece(
        cut(taken.pixels, *part), std::move(rest), transform, layer.id, history.revision());
}

bool FloatingPiece::fits(const PictureHistory &history) const noexcept
{
    return history.revision() == m_revision && history.activeLayer().id == m_layerId;
}

domain::Document FloatingPiece::placed(
    const PictureHistory &history, Workers &workers, bool smooth) const
{
    const domain::Document &picture = history.picture();
    const PixelRect whole {
        .left = 0, .top = 0, .right = picture.width(), .bottom = picture.height()};
    const PixelRect box = wholePixels(m_transform.bounds());
    PixelRect area = box.united(m_rest.bounds());
    if (!domain::isValidPictureSize(area.width(), area.height())) {
        area = whole;
    }
    const domain::Layer before = domain::grownTo(m_rest, area);
    domain::Layer live = before;
    const domain::Affine matrix = m_transform.matrix();
    // quando a peça só andou pixels inteiros, o mais perto é o próprio pixel
    const bool blend = smooth && !m_transform.keepsPixels();
    repaint(before, live, box.intersected(area), workers,
        [this, &matrix, blend](
            domain::RgbaImage &pixels, int left, int top, const PixelRect &part) {
            domain::drawTransformed(pixels, left, top, part, m_piece, matrix, blend);
        });
    return picture.replacing(live);
}

bool FloatingPiece::apply(PictureHistory &history, Workers &workers) const
{
    if (m_transform.isIdentity() || !fits(history)) {
        return false;
    }
    history.commit(placed(history, workers, true));
    return true;
}

} // namespace click::application
