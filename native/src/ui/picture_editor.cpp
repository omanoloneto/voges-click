#include "ui/picture_editor.h"

#include "domain/document_difference.h"
#include "ui/canvas_view.h"

#include <algorithm>
#include <cmath>

namespace click::ui {

namespace {

// o ponto da tela é contínuo; o traço anda em pixels da figura
domain::Point pointOf(QPointF at)
{
    return {.x = at.x(), .y = at.y()};
}

// o colchete do 1.x anda 10 % do tamanho, ao menos 1 px
double nextSize(double size, int direction)
{
    const double step = std::max(1.0, std::round(size * 0.1));
    return std::clamp(size + direction * step, PictureEditor::minSize, PictureEditor::maxSize);
}

} // namespace

PictureEditor::PictureEditor(CanvasView &canvas, domain::Document picture, QObject *parent)
    : QObject(parent)
    , m_canvas(canvas)
    , m_history(std::make_unique<application::PictureHistory>(std::move(picture)))
    , m_pen {.kind = domain::PenKind::Brush,
          .color = {.r = 0, .g = 0, .b = 0, .a = 255},
          .width = 12,
          .hardness = 0.8}
{
    connect(&m_canvas, &CanvasView::penPressed, this, &PictureEditor::press);
    connect(&m_canvas, &CanvasView::penMoved, this, &PictureEditor::move);
    connect(&m_canvas, &CanvasView::penReleased, this, &PictureEditor::release);
    m_canvas.showPicture(m_history->picture());
}

void PictureEditor::open(domain::Document picture)
{
    cancelStroke();
    m_history->replace(std::move(picture));
    m_canvas.showPicture(m_history->picture());
    Q_EMIT historyChanged();
}

void PictureEditor::setTool(domain::PenKind kind)
{
    m_pen.kind = kind;
    Q_EMIT penChanged();
}

void PictureEditor::setSize(double size)
{
    m_pen.width = std::clamp(size, minSize, maxSize);
    Q_EMIT penChanged();
}

void PictureEditor::setHardness(double hardness)
{
    m_pen.hardness = std::clamp(hardness, 0.0, 1.0);
    Q_EMIT penChanged();
}

void PictureEditor::stepSize(int direction)
{
    setSize(nextSize(m_pen.width, direction));
}

void PictureEditor::stepHardness(int direction)
{
    // as chaves do 1.x: um quarto de cada vez
    setHardness(std::round((m_pen.hardness + direction * 0.25) * 4) / 4);
}

bool PictureEditor::canUndo() const noexcept
{
    return m_history->canUndo();
}

bool PictureEditor::canRedo() const noexcept
{
    return m_history->canRedo();
}

void PictureEditor::undo()
{
    cancelStroke();
    const domain::Document before = m_history->picture();
    m_history->undo();
    showChange(before);
}

void PictureEditor::redo()
{
    cancelStroke();
    const domain::Document before = m_history->picture();
    m_history->redo();
    showChange(before);
}

void PictureEditor::showChange(const domain::Document &before)
{
    m_canvas.updatePicture(m_history->picture(), domain::changedArea(before, m_history->picture()));
    Q_EMIT historyChanged();
}

void PictureEditor::press(QPointF at, qreal pressure)
{
    static_cast<void>(pressure);
    cancelStroke();
    m_stroke.emplace(*m_history, m_pen, pointOf(at));
    if (m_stroke->paints()) {
        m_canvas.updatePicture(m_stroke->preview(), m_stroke->started());
    }
}

void PictureEditor::move(QPointF at, qreal pressure)
{
    static_cast<void>(pressure);
    if (!m_stroke.has_value()) {
        return;
    }
    if (const auto changed = m_stroke->moveTo(pointOf(at)); changed.has_value()) {
        m_canvas.updatePicture(m_stroke->preview(), changed);
    }
}

void PictureEditor::release()
{
    if (!m_stroke.has_value()) {
        return;
    }
    const bool painted = m_stroke->paints();
    m_stroke->finish();
    m_stroke.reset();
    if (painted) {
        // a figura do histórico é a do traço: os mesmos tiles, nada a refazer na tela
        m_canvas.updatePicture(m_history->picture(), std::nullopt);
        Q_EMIT historyChanged();
    }
}

// Um traço pela metade some: a figura volta a ser a do histórico.
void PictureEditor::cancelStroke()
{
    if (!m_stroke.has_value()) {
        return;
    }
    const domain::Document shown = m_stroke->preview();
    m_stroke.reset();
    m_canvas.updatePicture(m_history->picture(), domain::changedArea(shown, m_history->picture()));
}

} // namespace click::ui
