#include "application/mark_drag.h"

#include "application/tile_painting.h"
#include "domain/layer_room.h"

namespace click::application {

namespace {

using domain::PixelRect;

PixelRect boundsOf(const Mark &mark)
{
    return std::visit([](const auto &each) { return each.bounds(); }, mark);
}

bool isEmpty(const Mark &mark)
{
    return std::visit([](const auto &each) { return each.isEmpty(); }, mark);
}

} // namespace

MarkDrag::MarkDrag(
    PictureHistory &history, Workers &workers, const Mark &mark, const domain::Selection *inside)
    : m_history(history)
    , m_workers(workers)
    , m_inside(inside)
    , m_preview(history.picture())
    , m_before(history.activeLayer())
    , m_live(m_before)
    , m_mark(mark)
    , m_paints(m_before.visible)
{
    if (!m_paints) {
        return;
    }
    const PixelRect picture {
        .left = 0, .top = 0, .right = m_preview.width(), .bottom = m_preview.height()};
    m_before = domain::grownTo(m_before, domain::roomFor(m_before, picture));
    m_live = m_before;
    update(mark);
}

std::optional<PixelRect> MarkDrag::update(const Mark &mark)
{
    if (!m_paints || m_finished) {
        return std::nullopt;
    }
    const PixelRect picture {
        .left = 0, .top = 0, .right = m_preview.width(), .bottom = m_preview.height()};
    // o que a marca de antes pintou volta a ser o de antes, e a nova pinta por cima
    const PixelRect area = boundsOf(m_mark).united(boundsOf(mark)).intersected(picture);
    m_mark = mark;
    if (area.isEmpty()) {
        return std::nullopt;
    }
    repaint(
        m_before, m_live, area, m_workers,
        [this](domain::RgbaImage &pixels, int left, int top, const PixelRect &part) {
            std::visit([&](const auto &each) { each.paint(pixels, left, top, part); }, m_mark);
        },
        m_inside);
    m_preview = m_preview.replacing(m_live);
    return area;
}

bool MarkDrag::finish()
{
    if (!m_paints || m_finished) {
        return false;
    }
    m_finished = true;
    if (isEmpty(m_mark)) {
        return false;
    }
    m_history.commit(m_preview);
    return true;
}

} // namespace click::application
