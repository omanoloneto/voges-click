#include "application/paint_stroke.h"

#include "domain/picture_limits.h"

#include <cassert>

namespace click::application {

namespace {

using domain::PixelRect;

// A área que a camada passa a ocupar: a dela mais a da figura. Uma camada que
// assim passaria do tamanho máximo fica só com a parte dentro da figura.
PixelRect roomFor(const domain::Layer &layer, const PixelRect &picture)
{
    const PixelRect both = layer.bounds().united(picture);
    if (!domain::isValidPictureSize(both.width(), both.height())) {
        return picture;
    }
    return both;
}

} // namespace

PaintStroke::PaintStroke(PictureHistory &history, const domain::Pen &pen, domain::Point start)
    : m_history(history)
    , m_preview(history.picture())
    , m_before(history.activeLayer())
    , m_live(m_before)
{
    if (!m_before.visible) {
        return;
    }
    const PixelRect picture {
        .left = 0, .top = 0, .right = m_preview.width(), .bottom = m_preview.height()};
    const PixelRect room = roomFor(m_before, picture);
    m_before.pixels =
        m_before.pixels.resized(room.translated(-m_before.offsetX, -m_before.offsetY));
    m_before.offsetX = room.left;
    m_before.offsetY = room.top;
    m_live = m_before;
    m_stroke.emplace(pen, start);
    m_started = paintArea(m_stroke->bounds());
}

std::optional<PixelRect> PaintStroke::moveTo(domain::Point point)
{
    if (!m_stroke.has_value() || m_finished) {
        return std::nullopt;
    }
    return paintArea(m_stroke->add(point));
}

std::optional<PixelRect> PaintStroke::paintArea(const PixelRect &area)
{
    if (!m_stroke.has_value()) {
        return std::nullopt;
    }
    const PixelRect picture {
        .left = 0, .top = 0, .right = m_preview.width(), .bottom = m_preview.height()};
    const PixelRect inside = area.intersected(picture).intersected(m_live.bounds());
    if (inside.isEmpty()) {
        return std::nullopt;
    }
    // o traço é pintado do zero sobre os pixels de antes dele: assim um
    // movimento não pinta de novo por cima do anterior
    const PixelRect local = inside.translated(-m_before.offsetX, -m_before.offsetY);
    domain::RgbaImage patch = m_before.pixels.region(local);
    m_stroke->paint(patch, inside.left, inside.top, inside);
    m_live.pixels = m_live.pixels.patched(patch, local.left, local.top);
    m_preview = m_preview.replacing(m_live);
    return inside;
}

void PaintStroke::finish()
{
    if (!m_stroke.has_value() || m_finished) {
        return;
    }
    m_finished = true;
    m_history.commit(m_preview);
}

} // namespace click::application
