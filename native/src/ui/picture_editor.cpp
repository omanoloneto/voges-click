#include "ui/picture_editor.h"

#include "application/layer_commands.h"
#include "domain/compositor.h"
#include "ui/canvas_view.h"

#include <QGuiApplication>

#include <algorithm>
#include <cmath>

namespace click::ui {

namespace {

// o ponto da tela é contínuo; o traço anda em pixels da figura
domain::Point pointOf(QPointF at)
{
    return {.x = at.x(), .y = at.y()};
}

} // namespace

PictureEditor::PictureEditor(CanvasView &canvas, application::Workers &workers,
    application::PictureHistory &picture, QObject *parent)
    : QObject(parent)
    , m_canvas(canvas)
    , m_workers(workers)
    , m_history(&picture)
{
    connect(&m_canvas, &CanvasView::penPressed, this, &PictureEditor::press);
    connect(&m_canvas, &CanvasView::penMoved, this, &PictureEditor::move);
    connect(&m_canvas, &CanvasView::penReleased, this, &PictureEditor::release);
    m_canvas.showPicture(m_history->picture());
}

void PictureEditor::show(application::PictureHistory &picture)
{
    cancelStroke();
    m_history = &picture;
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

void PictureEditor::changeTools(const std::function<void(application::ToolSettings &)> &change)
{
    change(m_tools);
    Q_EMIT toolsChanged();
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

void PictureEditor::showChange()
{
    m_canvas.updatePicture(m_history->picture());
    Q_EMIT historyChanged();
}

void PictureEditor::press(QPointF at, qreal pressure)
{
    cancelStroke();
    const std::optional<domain::Pen> pen = m_tools.pen();
    if (!pen.has_value()) {
        pick(at);
        return;
    }
    m_stroke.emplace(*m_history, m_workers, *pen, pointOf(at), pressure);
    if (m_stroke->paints()) {
        m_canvas.updatePicture(m_stroke->preview());
    }
}

void PictureEditor::pick(QPointF at)
{
    const domain::Document &picture = m_history->picture();
    const auto x = static_cast<int>(std::floor(at.x()));
    const auto y = static_cast<int>(std::floor(at.y()));
    if (x < 0 || y < 0 || x >= picture.width() || y >= picture.height()) {
        return;
    }
    const domain::Rgba color = domain::shownAt(picture, x, y);
    // onde nada pinta não há cor para pegar
    if (color.a == 0) {
        return;
    }
    const bool background = QGuiApplication::keyboardModifiers().testFlag(Qt::AltModifier);
    changeTools([color, background](application::ToolSettings &tools) {
        if (background) {
            tools.setBackground(color);
        } else {
            tools.setForeground(color);
        }
    });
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
