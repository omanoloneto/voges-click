#include "ui/picture_editor.h"

#include "application/fill.h"
#include "application/layer_commands.h"
#include "domain/compositor.h"
#include "ui/canvas_view.h"

#include <QGuiApplication>
#include <QTimer>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <cmath>
#include <exception>
#include <utility>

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
    // o balde em andamento era da figura de antes
    m_fillingPicture = nullptr;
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
    const application::Tool tool = m_tools.tool();
    // Alt + clique pega a cor enquanto se pinta, como no 1.x
    if (tool == application::Tool::Picker
        || QGuiApplication::keyboardModifiers().testFlag(Qt::AltModifier)) {
        pick(at);
        return;
    }
    if (tool == application::Tool::Fill) {
        fill(at);
        return;
    }
    if (tool == application::Tool::Text) {
        Q_EMIT textRequested(at);
        return;
    }
    if (tool == application::Tool::Gradient || application::shapeOf(tool).has_value()) {
        const domain::Point start = pointOf(at);
        m_markStart =
            tool == application::Tool::Gradient ? start : domain::snapped(start, m_tools.size());
        m_markDrag.emplace(*m_history, m_workers, markTo(at));
        return;
    }
    const std::optional<domain::Pen> pen = m_tools.pen();
    if (!pen.has_value()) {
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
    // com o conta-gotas, o Alt pega a cor de fundo; com as outras, o Alt já é o conta-gotas
    const bool background = m_tools.tool() == application::Tool::Picker
        && QGuiApplication::keyboardModifiers().testFlag(Qt::AltModifier);
    changeTools([color, background](application::ToolSettings &tools) {
        if (background) {
            tools.setBackground(color);
        } else {
            tools.setForeground(color);
        }
    });
}

bool PictureEditor::isIdle() const noexcept
{
    return m_filling == nullptr || m_filling->isFinished();
}

void PictureEditor::fill(QPointF at)
{
    if (!isIdle()) {
        return;
    }
    if (m_filling == nullptr) {
        m_filling = new QFutureWatcher<std::optional<domain::Layer>>(this);
        connect(m_filling, &QFutureWatcher<std::optional<domain::Layer>>::finished, this,
            &PictureEditor::showFilled);
    }
    m_fillingPicture = m_history;
    m_fillingRevision = m_history->revision();
    const domain::Document picture = m_history->picture();
    const domain::Layer layer = m_history->activeLayer();
    const auto x = static_cast<int>(std::floor(at.x()));
    const auto y = static_cast<int>(std::floor(at.y()));
    const domain::Rgba color = m_tools.foreground();
    const double opacity = m_tools.opacity();
    const int tolerance = m_tools.tolerance();
    m_filling->setFuture(QtConcurrent::run(
        // numa thread de trabalho, o que escapar derrubaria o app; faltar memória numa figura
        // grande só deixa de pintar. O que o clang-tidy vê é a cópia do resultado.
        // NOLINTNEXTLINE(bugprone-exception-escape)
        [picture, layer, x, y, color, opacity, tolerance] -> std::optional<domain::Layer> {
            try {
                return application::filledLayer(picture, layer, x, y, color, opacity, tolerance);
            } catch (const std::exception &) {
                return std::nullopt;
            }
        }));
}

void PictureEditor::showFilled()
{
    const std::optional<domain::Layer> &filled = m_filling->result();
    // outra figura na frente, ou esta mudou enquanto o balde calculava
    if (!filled.has_value() || m_fillingPicture != m_history
        || m_fillingRevision != m_history->revision()) {
        return;
    }
    m_history->commit(m_history->picture().replacing(*filled));
    showChange();
}

application::Mark PictureEditor::markTo(QPointF end) const
{
    const bool constrain = QGuiApplication::keyboardModifiers().testFlag(Qt::ShiftModifier);
    domain::Rgba color = m_tools.foreground();
    const auto strength = static_cast<std::uint8_t>(std::lround(m_tools.opacity() * 255));
    color.a = strength;
    const std::optional<domain::ShapeKind> shape = application::shapeOf(m_tools.tool());
    if (!shape.has_value()) {
        domain::Rgba to = m_tools.background();
        to.a = strength;
        const domain::Point point = pointOf(end);
        const domain::Document &picture = m_history->picture();
        return domain::GradientMark {.from = color,
            .to = to,
            .start = m_markStart,
            .end = constrain ? domain::constrained(m_markStart, point, domain::ShapeKind::Line)
                             : point,
            .area = {.left = 0, .top = 0, .right = picture.width(), .bottom = picture.height()}};
    }
    const domain::Point point = domain::snapped(pointOf(end), m_tools.size());
    return domain::ShapeMark {.kind = *shape,
        .color = color,
        .width = m_tools.size(),
        .filled = m_tools.filled(),
        .start = m_markStart,
        .end = constrain ? domain::constrained(m_markStart, point, *shape) : point};
}

void PictureEditor::drawPendingMark()
{
    const std::optional<QPointF> end = std::exchange(m_pendingMark, std::nullopt);
    if (!end.has_value()) {
        return;
    }
    const application::Mark mark = markTo(*end);
    if (m_markDrag.has_value() && m_markDrag->update(mark).has_value()) {
        m_canvas.updatePicture(m_markDrag->preview());
    }
}

void PictureEditor::move(QPointF at, qreal pressure)
{
    if (m_markDrag.has_value()) {
        if (!m_pendingMark.has_value()) {
            QTimer::singleShot(0, this, &PictureEditor::drawPendingMark);
        }
        m_pendingMark = at;
        return;
    }
    if (!m_stroke.has_value()) {
        return;
    }
    if (m_stroke->moveTo(pointOf(at), pressure).has_value()) {
        m_canvas.updatePicture(m_stroke->preview());
    }
}

void PictureEditor::release()
{
    if (m_markDrag.has_value()) {
        drawPendingMark();
        const bool drawn = m_markDrag.has_value() && m_markDrag->finish();
        m_markDrag.reset();
        m_canvas.updatePicture(m_history->picture());
        if (drawn) {
            Q_EMIT historyChanged();
        }
        return;
    }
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
    m_pendingMark.reset();
    if (!m_stroke.has_value() && !m_markDrag.has_value()) {
        return;
    }
    m_stroke.reset();
    m_markDrag.reset();
    m_canvas.updatePicture(m_history->picture());
}

} // namespace click::ui
