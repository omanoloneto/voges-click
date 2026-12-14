#include "application/paint_stroke.h"

#include "domain/layer_room.h"

#include <cassert>
#include <optional>
#include <vector>

namespace click::application {

using domain::PixelRect;

PaintStroke::PaintStroke(PictureHistory &history, Workers &workers, const domain::Pen &pen,
    domain::Point start, double pressure)
    : m_history(history)
    , m_workers(workers)
    , m_preview(history.picture())
    , m_before(history.activeLayer())
    , m_live(m_before)
{
    if (!m_before.visible) {
        return;
    }
    const PixelRect picture {
        .left = 0, .top = 0, .right = m_preview.width(), .bottom = m_preview.height()};
    m_before = domain::grownTo(m_before, domain::roomFor(m_before, picture));
    m_live = m_before;
    m_stroke.emplace(pen, start, pressure);
    m_started = paintArea(m_stroke->bounds());
}

std::optional<PixelRect> PaintStroke::moveTo(domain::Point point, double pressure)
{
    if (!m_stroke.has_value() || m_finished) {
        return std::nullopt;
    }
    return paintArea(m_stroke->add(point, pressure));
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
    // movimento não pinta de novo por cima do anterior. Cada tile da camada que
    // a área toca é um pedaço, pintado ao mesmo tempo que os outros.
    const PixelRect local = inside.translated(-m_before.offsetX, -m_before.offsetY);
    std::vector<PixelRect> pieces;
    const auto first = [](int value) {
        return value - (((value % domain::tileSize) + domain::tileSize) % domain::tileSize);
    };
    for (int top = first(local.top); top < local.bottom; top += domain::tileSize) {
        for (int left = first(local.left); left < local.right; left += domain::tileSize) {
            const PixelRect piece = local.intersected({.left = left,
                .top = top,
                .right = left + domain::tileSize,
                .bottom = top + domain::tileSize});
            if (!piece.isEmpty()) {
                pieces.push_back(piece);
            }
        }
    }
    std::vector<std::optional<domain::RgbaImage>> patches(pieces.size());
    m_workers.run(pieces.size(), [this, &pieces, &patches](std::size_t index) {
        const PixelRect &piece = pieces[index];
        domain::RgbaImage patch = m_before.pixels.region(piece);
        const PixelRect inPicture = piece.translated(m_before.offsetX, m_before.offsetY);
        m_stroke->paint(patch, inPicture.left, inPicture.top, inPicture);
        patches[index] = std::move(patch);
    });
    for (std::size_t index = 0; index < pieces.size(); ++index) {
        if (const auto &patch = patches[index]; patch.has_value()) {
            m_live.pixels = m_live.pixels.patched(*patch, pieces[index].left, pieces[index].top);
        }
    }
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
