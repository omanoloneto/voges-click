#include "ui/selection_overlay.h"

#include "application/tool_settings.h"
#include "ui/canvas_view.h"
#include "ui/picture_editor.h"

#include <QEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPolygonF>
#include <QTimer>

#include <algorithm>

namespace click::ui {

namespace {

constexpr int dash = 4;

} // namespace

SelectionOverlay::SelectionOverlay(CanvasView &canvas, const PictureEditor &editor)
    : QWidget(&canvas)
    , m_canvas(canvas)
    , m_editor(editor)
    , m_march(new QTimer(this))
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    resize(canvas.size());
    canvas.installEventFilter(this);
    // as formigas andam, como em todo editor de imagem
    m_march->setInterval(150);
    connect(m_march, &QTimer::timeout, this, [this] {
        m_dashOffset = (m_dashOffset + 1) % (dash * 2);
        update();
    });
    connect(&m_editor, &PictureEditor::selectionChanged, this, &SelectionOverlay::selectionChanged);
    connect(&m_canvas, &CanvasView::viewChanged, this, [this] { update(); });
    selectionChanged();
}

bool SelectionOverlay::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == &m_canvas && event->type() == QEvent::Resize) {
        resize(m_canvas.size());
    }
    return QWidget::eventFilter(watched, event);
}

void SelectionOverlay::selectionChanged()
{
    const domain::Selection *selection = m_editor.selection();
    m_outline =
        selection == nullptr ? std::vector<domain::Selection::Segment> {} : selection->outline();
    const bool shown =
        !m_outline.empty() || !m_editor.selectionDrag().empty() || m_editor.cropBox().has_value();
    if (shown && !m_march->isActive()) {
        m_march->start();
    } else if (!shown) {
        m_march->stop();
    }
    update();
}

void SelectionOverlay::paintEvent(QPaintEvent * /*event*/)
{
    const Viewport &view = m_canvas.viewport();
    const auto toView = [&view](domain::Point point) {
        const domain::Point at = view.toView(point);
        return QPointF(at.x, at.y);
    };
    QPainterPath path;
    for (const auto &[from, to] : m_outline) {
        path.moveTo(toView(from));
        path.lineTo(toView(to));
    }
    const std::vector<domain::Point> &drag = m_editor.selectionDrag();
    if (drag.size() >= 2) {
        const application::Tool tool = m_editor.tools().tool();
        if (tool == application::Tool::Lasso) {
            QPolygonF line;
            for (const domain::Point &point : drag) {
                line << toView(point);
            }
            path.addPolygon(line);
        } else {
            const QRectF box = QRectF(toView(drag.front()), toView(drag.back())).normalized();
            if (tool == application::Tool::EllipseMarquee) {
                path.addEllipse(box);
            } else {
                path.addRect(box);
            }
        }
    }
    QPainter painter(this);
    if (const auto &crop = m_editor.cropBox(); crop.has_value()) {
        // o que o corte tira fica escuro
        const QRectF box = QRectF(
            toView({.x = static_cast<double>(crop->left), .y = static_cast<double>(crop->top)}),
            toView(
                {.x = static_cast<double>(crop->right), .y = static_cast<double>(crop->bottom)}));
        QPainterPath outside;
        outside.addRect(QRectF(rect()));
        outside.addRect(box);
        painter.fillPath(outside, QColor(0, 0, 0, 110));
        path.addRect(box);
    }
    if (const domain::FreeTransform *transform = m_editor.transform(); transform != nullptr) {
        // a caixa girada e os oito quadradinhos que esticam
        QPolygonF box;
        for (const domain::Point &corner : transform->corners()) {
            box << toView(corner);
        }
        painter.setPen(QPen(QColor(0, 120, 215), 1.5));
        painter.setBrush(Qt::NoBrush);
        painter.drawPolygon(box);
        constexpr double half = 4;
        painter.setBrush(Qt::white);
        for (const domain::TransformHandle handle : domain::transformHandles) {
            const QPointF at = toView(transform->pointOf(handle));
            painter.drawRect(QRectF(at.x() - half, at.y() - half, half * 2, half * 2));
        }
        painter.setBrush(Qt::NoBrush);
    }
    if (path.isEmpty()) {
        return;
    }
    painter.setPen(QPen(Qt::white, 1));
    painter.drawPath(path);
    QPen dashes(Qt::black, 1, Qt::CustomDashLine);
    dashes.setDashPattern({dash, dash});
    dashes.setDashOffset(m_dashOffset);
    painter.setPen(dashes);
    painter.drawPath(path);
}

} // namespace click::ui
