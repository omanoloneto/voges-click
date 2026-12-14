#include "ui/picture_editor.h"

#include "application/layer_commands.h"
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

PictureEditor::PictureEditor(
    CanvasView &canvas, application::Workers &workers, domain::Document picture, QObject *parent)
    : QObject(parent)
    , m_canvas(canvas)
    , m_workers(workers)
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

void PictureEditor::setActiveLayer(int id)
{
    apply([id](application::PictureHistory &history) {
        const int before = history.activeLayerId();
        history.setActiveLayer(id);
        return history.activeLayerId() != before;
    });
}

void PictureEditor::setActiveLayerOpacity(double opacity)
{
    apply([opacity](application::PictureHistory &history) {
        return application::setActiveLayerOpacity(history, opacity);
    });
}

void PictureEditor::apply(const std::function<bool(application::PictureHistory &)> &command)
{
    cancelStroke();
    if (command(*m_history)) {
        showChange();
    }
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
    m_history->undo();
    showChange();
}

void PictureEditor::redo()
{
    cancelStroke();
    m_history->redo();
    showChange();
}

void PictureEditor::markSaved(std::uint64_t revision)
{
    if (revision != m_history->revision()) {
        return;
    }
    m_history->markSaved();
    Q_EMIT historyChanged();
}

void PictureEditor::showChange()
{
    m_canvas.updatePicture(m_history->picture());
    Q_EMIT historyChanged();
}

void PictureEditor::press(QPointF at, qreal pressure)
{
    cancelStroke();
    m_stroke.emplace(*m_history, m_workers, m_pen, pointOf(at), pressure);
    if (m_stroke->paints()) {
        m_canvas.updatePicture(m_stroke->preview());
    }
}

void PictureEditor::move(QPointF at, qreal pressure)
{
    if (!m_stroke.has_value()) {
        return;
    }
    if (m_stroke->moveTo(pointOf(at), pressure).has_value()) {
        m_canvas.updatePicture(m_stroke->preview());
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
        // a figura do histórico é a do traço: os mesmos tiles, nada a enviar de novo
        m_canvas.updatePicture(m_history->picture());
        Q_EMIT historyChanged();
    }
}

// Um traço pela metade some: a figura volta a ser a do histórico.
void PictureEditor::cancelStroke()
{
    if (!m_stroke.has_value()) {
        return;
    }
    m_stroke.reset();
    m_canvas.updatePicture(m_history->picture());
}

} // namespace click::ui
