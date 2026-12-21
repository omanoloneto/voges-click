#include "ui/picture_editor.h"

#include "application/fill.h"
#include "application/layer_commands.h"
#include "application/selection_commands.h"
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
    application::OpenPicture &picture, QObject *parent)
    : QObject(parent)
    , m_canvas(canvas)
    , m_workers(workers)
    , m_picture(&picture)
    , m_history(&picture.history)
{
    connect(&m_canvas, &CanvasView::penPressed, this, &PictureEditor::press);
    connect(&m_canvas, &CanvasView::penMoved, this, &PictureEditor::move);
    connect(&m_canvas, &CanvasView::penReleased, this, &PictureEditor::release);
    connect(&m_canvas, &CanvasView::nudgeRequested, this, &PictureEditor::nudge);
    connect(&m_canvas, &CanvasView::confirmRequested, this, &PictureEditor::confirm);
    connect(&m_canvas, &CanvasView::cancelRequested, this, &PictureEditor::cancel);
    m_canvas.showPicture(m_history->picture());
}

void PictureEditor::show(application::OpenPicture &picture)
{
    applyTransform();
    cancelStroke();
    // o balde em andamento era da figura de antes
    m_fillingPicture = nullptr;
    m_picture = &picture;
    m_history = &picture.history;
    m_cropBox.reset();
    m_canvas.showPicture(m_history->picture());
    Q_EMIT historyChanged();
    Q_EMIT selectionChanged();
}

void PictureEditor::setSelection(std::shared_ptr<const domain::Selection> selection)
{
    m_picture->selection = std::move(selection);
    Q_EMIT selectionChanged();
}

void PictureEditor::select(std::optional<domain::Selection> selection)
{
    cancelStroke();
    setSelection(selection.has_value()
            ? std::make_shared<const domain::Selection>(std::move(*selection))
            : nullptr);
}

void PictureEditor::selectAll()
{
    cancelStroke();
    const domain::Document &picture = m_history->picture();
    setSelection(std::make_shared<const domain::Selection>(
        domain::Selection::all(picture.width(), picture.height())));
}

void PictureEditor::deselect()
{
    cancelStroke();
    if (m_picture->selection != nullptr) {
        setSelection(nullptr);
    }
}

void PictureEditor::invertSelection()
{
    cancelStroke();
    if (m_picture->selection == nullptr) {
        selectAll();
        return;
    }
    auto inverted = m_picture->selection->inverted();
    setSelection(inverted.has_value()
            ? std::make_shared<const domain::Selection>(std::move(*inverted))
            : nullptr);
}

void PictureEditor::deleteSelection()
{
    const std::shared_ptr<const domain::Selection> inside = m_picture->selection;
    if (inside == nullptr) {
        return;
    }
    apply([this, &inside](application::PictureHistory &history) {
        return application::clearSelected(history, m_workers, *inside);
    });
}

void PictureEditor::fillSelection(bool background)
{
    const domain::Rgba color = background ? m_tools.background() : m_tools.foreground();
    const std::shared_ptr<const domain::Selection> inside = m_picture->selection;
    apply([this, color, &inside](application::PictureHistory &history) {
        return application::fillSelected(history, m_workers, color, inside.get());
    });
}

application::ColorAdjustment PictureEditor::beginAdjustment()
{
    dropTransform();
    cancelStroke();
    return {*m_history, m_picture->selection};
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
    dropTransform();
    cancelStroke();
    if (command(*m_history)) {
        showChange();
    }
}

void PictureEditor::changeTools(const std::function<void(application::ToolSettings &)> &change)
{
    const application::Tool before = m_tools.tool();
    change(m_tools);
    // trocar de ferramenta aplica a transformação, como no 1.x
    if (m_tools.tool() != before) {
        applyTransform();
    }
    // a caixa de corte só existe com a ferramenta dela
    if (m_cropBox.has_value() && m_tools.tool() != application::Tool::Crop) {
        m_cropBox.reset();
        Q_EMIT selectionChanged();
    }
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
    dropTransform();
    cancelStroke();
    m_history->undo();
    showChange();
}

void PictureEditor::redo()
{
    dropTransform();
    cancelStroke();
    m_history->redo();
    showChange();
}

void PictureEditor::showChange()
{
    // a figura mudou de tamanho, como num corte: a seleção era da figura de antes
    if (const domain::Selection *inside = m_picture->selection.get(); inside != nullptr
        && (inside->pictureWidth() != picture().width()
            || inside->pictureHeight() != picture().height())) {
        setSelection(nullptr);
    }
    m_canvas.updatePicture(m_history->picture());
    Q_EMIT historyChanged();
}

void PictureEditor::press(QPointF at, qreal pressure)
{
    if (m_floating.has_value()) {
        if (!m_floating->fits(*m_history)) {
            dropTransform();
        } else {
            // os quadradinhos são pegos a alguns pixels da tela, em qualquer zoom
            constexpr double handleReach = 8;
            m_floating->transform().startDrag(pointOf(at), handleReach / m_canvas.zoom());
            return;
        }
    }
    cancelStroke();
    const application::Tool tool = m_tools.tool();
    if (application::selects(tool)) {
        startSelecting(at);
        return;
    }
    if (tool == application::Tool::Move) {
        m_moveStart = at;
        m_moved = {};
        return;
    }
    if (tool == application::Tool::Crop) {
        m_cropStart = clamped(at);
        m_cropBox.reset();
        Q_EMIT selectionChanged();
        return;
    }
    // Alt + clique pega a cor enquanto se pinta, como no 1.x
    if (tool == application::Tool::Picker
        || (m_tools.picksWithAlt()
            && QGuiApplication::keyboardModifiers().testFlag(Qt::AltModifier))) {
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
        m_paintInside = m_picture->selection;
        m_markDrag.emplace(*m_history, m_workers, markTo(at), m_paintInside.get());
        return;
    }
    const std::optional<domain::Pen> pen = m_tools.pen();
    if (!pen.has_value()) {
        return;
    }
    m_paintInside = m_picture->selection;
    m_stroke.emplace(*m_history, m_workers, *pen, pointOf(at), pressure, m_paintInside.get());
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
    const std::shared_ptr<const domain::Selection> inside = m_picture->selection;
    m_filling->setFuture(QtConcurrent::run(
        // numa thread de trabalho, o que escapar derrubaria o app; faltar memória numa figura
        // grande só deixa de pintar. O que o clang-tidy vê é a cópia do resultado.
        // NOLINTNEXTLINE(bugprone-exception-escape)
        [picture, layer, x, y, color, opacity, tolerance, inside] -> std::optional<domain::Layer> {
            try {
                return application::filledLayer(
                    picture, layer, x, y, color, opacity, tolerance, inside.get());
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

void PictureEditor::startSelecting(QPointF at)
{
    const Qt::KeyboardModifiers keys = QGuiApplication::keyboardModifiers();
    m_combine = Combine::Replace;
    if (keys.testFlag(Qt::ShiftModifier)) {
        m_combine = Combine::Add;
    } else if (keys.testFlag(Qt::AltModifier)) {
        m_combine = Combine::Subtract;
    }
    m_selecting = true;
    m_selectionDrag = {clamped(at)};
}

domain::Point PictureEditor::clamped(QPointF at) const
{
    const domain::Document &picture = m_history->picture();
    return {.x = std::clamp(at.x(), 0.0, static_cast<double>(picture.width())),
        .y = std::clamp(at.y(), 0.0, static_cast<double>(picture.height()))};
}

void PictureEditor::dragSelection(QPointF at)
{
    const domain::Point point = clamped(at);
    if (m_tools.tool() == application::Tool::Lasso) {
        if (point != m_selectionDrag.back()) {
            m_selectionDrag.push_back(point);
        }
    } else {
        m_selectionDrag.resize(1);
        m_selectionDrag.push_back(point);
    }
    Q_EMIT selectionChanged();
}

void PictureEditor::endSelecting()
{
    m_selecting = false;
    const std::vector<domain::Point> points = std::exchange(m_selectionDrag, {});
    const domain::Document &picture = m_history->picture();
    std::optional<domain::Selection> dragged;
    if (m_tools.tool() == application::Tool::Lasso) {
        dragged = domain::Selection::polygon(picture.width(), picture.height(), points);
    } else if (points.size() == 2) {
        // a caixa cai em pixels inteiros, como no 1.x
        const domain::PixelRect box {
            .left = static_cast<int>(std::floor(std::min(points[0].x, points[1].x))),
            .top = static_cast<int>(std::floor(std::min(points[0].y, points[1].y))),
            .right = static_cast<int>(std::ceil(std::max(points[0].x, points[1].x))),
            .bottom = static_cast<int>(std::ceil(std::max(points[0].y, points[1].y)))};
        dragged = m_tools.tool() == application::Tool::Marquee
            ? domain::Selection::rectangle(picture.width(), picture.height(), box)
            : domain::Selection::ellipse(picture.width(), picture.height(), box);
    }
    const std::shared_ptr<const domain::Selection> &current = m_picture->selection;
    if (!dragged.has_value()) {
        // um clique sem arrastar tira a seleção, como no 1.x
        setSelection(m_combine == Combine::Replace ? nullptr : current);
        return;
    }
    if (current == nullptr || m_combine == Combine::Replace) {
        setSelection(m_combine == Combine::Subtract
                ? nullptr
                : std::make_shared<const domain::Selection>(std::move(*dragged)));
        return;
    }
    if (m_combine == Combine::Add) {
        setSelection(std::make_shared<const domain::Selection>(current->united(*dragged)));
        return;
    }
    auto rest = current->without(*dragged);
    setSelection(
        rest.has_value() ? std::make_shared<const domain::Selection>(std::move(*rest)) : nullptr);
}

QPoint PictureEditor::moveShift(QPointF at) const
{
    QPointF shift = at - m_moveStart.value_or(at);
    if (QGuiApplication::keyboardModifiers().testFlag(Qt::ShiftModifier)) {
        if (std::abs(shift.x()) > std::abs(shift.y())) {
            shift.setY(0);
        } else {
            shift.setX(0);
        }
    }
    return {static_cast<int>(std::lround(shift.x())), static_cast<int>(std::lround(shift.y()))};
}

void PictureEditor::nudge(int dx, int dy)
{
    if (m_floating.has_value()) {
        m_floating->transform().moveBy(
            {.x = static_cast<double>(dx), .y = static_cast<double>(dy)});
        showFloating(true);
        return;
    }
    if (m_tools.tool() != application::Tool::Move) {
        return;
    }
    apply([dx, dy](application::PictureHistory &history) {
        return application::moveActiveLayerBy(history, dx, dy);
    });
}

void PictureEditor::confirm()
{
    if (m_floating.has_value()) {
        applyTransform();
        return;
    }
    const std::optional<domain::PixelRect> chosen = std::exchange(m_cropBox, std::nullopt);
    if (!chosen.has_value()) {
        return;
    }
    const domain::PixelRect box = *chosen;
    apply(
        [box](application::PictureHistory &history) { return application::cropTo(history, box); });
    Q_EMIT selectionChanged();
}

void PictureEditor::cancel()
{
    if (m_floating.has_value()) {
        dropTransform();
        return;
    }
    cancelStroke();
    if (m_cropBox.has_value()) {
        m_cropBox.reset();
        Q_EMIT selectionChanged();
        return;
    }
    deselect();
}

void PictureEditor::beginTransform()
{
    if (m_floating.has_value()) {
        return;
    }
    cancelStroke();
    m_cropBox.reset();
    m_floating = application::FloatingPiece::lift(*m_history, m_picture->selection.get());
    if (m_floating.has_value()) {
        showFloating(true);
    }
    Q_EMIT selectionChanged();
}

void PictureEditor::showFloating(bool smooth)
{
    m_floatingPending = false;
    if (m_floating.has_value()) {
        m_canvas.updatePicture(m_floating->placed(*m_history, m_workers, smooth));
    }
    Q_EMIT selectionChanged();
}

void PictureEditor::applyTransform()
{
    const std::optional<application::FloatingPiece> lifted =
        std::exchange(m_floating, std::nullopt);
    if (!lifted.has_value()) {
        return;
    }
    const application::FloatingPiece &floating = *lifted;
    if (!floating.apply(*m_history, m_workers)) {
        m_canvas.updatePicture(m_history->picture());
        Q_EMIT selectionChanged();
        return;
    }
    // a seleção vai junto com o que ela escolheu
    if (const domain::Selection *inside = m_picture->selection.get(); inside != nullptr) {
        auto moved = inside->transformed(floating.transform().imageMatrix());
        m_picture->selection = moved.has_value()
            ? std::make_shared<const domain::Selection>(std::move(*moved))
            : nullptr;
    }
    showChange();
    Q_EMIT selectionChanged();
}

void PictureEditor::dropTransform()
{
    if (!m_floating.has_value()) {
        return;
    }
    m_floating.reset();
    m_canvas.updatePicture(m_history->picture());
    Q_EMIT selectionChanged();
}

void PictureEditor::move(QPointF at, qreal pressure)
{
    if (m_floating.has_value() && m_floating->transform().isDragging()) {
        const Qt::KeyboardModifiers keys = QGuiApplication::keyboardModifiers();
        m_floating->transform().drag(pointOf(at),
            {.constrain = keys.testFlag(Qt::ShiftModifier),
                .fromCenter = keys.testFlag(Qt::AltModifier)});
        // só o último movimento é desenhado, sem misturar pixels, para acompanhar o mouse
        if (!m_floatingPending) {
            m_floatingPending = true;
            QTimer::singleShot(0, this, [this] { showFloating(false); });
        }
        return;
    }
    if (m_cropStart.has_value()) {
        const domain::Point start = *m_cropStart;
        const domain::Point end = clamped(at);
        // a caixa cai em pixels inteiros, como no 1.x
        const domain::PixelRect box {.left = static_cast<int>(std::floor(std::min(start.x, end.x))),
            .top = static_cast<int>(std::floor(std::min(start.y, end.y))),
            .right = static_cast<int>(std::ceil(std::max(start.x, end.x))),
            .bottom = static_cast<int>(std::ceil(std::max(start.y, end.y)))};
        m_cropBox = box.isEmpty() ? std::nullopt : std::optional {box};
        Q_EMIT selectionChanged();
        return;
    }
    if (m_moveStart.has_value()) {
        const QPoint shift = moveShift(at);
        if (shift != m_moved) {
            m_moved = shift;
            m_canvas.updatePicture(
                application::withActiveLayerMoved(*m_history, shift.x(), shift.y()));
        }
        return;
    }
    if (m_selecting) {
        dragSelection(at);
        return;
    }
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
    m_cropStart.reset();
    if (m_floating.has_value() && m_floating->transform().isDragging()) {
        m_floating->transform().endDrag();
        showFloating(true);
        return;
    }
    if (m_moveStart.has_value()) {
        m_moveStart.reset();
        const QPoint shift = std::exchange(m_moved, {});
        if (!application::moveActiveLayerBy(*m_history, shift.x(), shift.y())) {
            return;
        }
        showChange();
        return;
    }
    if (m_selecting) {
        endSelecting();
        return;
    }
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
    if (m_moveStart.has_value()) {
        m_moveStart.reset();
        m_moved = {};
        m_canvas.updatePicture(m_history->picture());
    }
    if (m_selecting) {
        m_selecting = false;
        m_selectionDrag.clear();
        Q_EMIT selectionChanged();
    }
    if (!m_stroke.has_value() && !m_markDrag.has_value()) {
        return;
    }
    m_stroke.reset();
    m_markDrag.reset();
    m_canvas.updatePicture(m_history->picture());
}

} // namespace click::ui
