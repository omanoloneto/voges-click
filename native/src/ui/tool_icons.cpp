#include "ui/tool_icons.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QPolygonF>

namespace click::ui {

namespace {

// desenhado numa grade de 24 e guardado em 48, para a tela de alta densidade
constexpr int grid = 24;
constexpr int scale = 2;

void dashed(QPainter &painter, const QColor &ink)
{
    QPen pen(ink, 1.8, Qt::CustomDashLine, Qt::FlatCap);
    pen.setDashPattern({2, 1.5});
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
}

void draw(QPainter &painter, application::Tool tool, const QColor &ink)
{
    using application::Tool;
    const QPen line(ink, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(line);
    painter.setBrush(Qt::NoBrush);
    switch (tool) {
    case Tool::Move: {
        // quatro setas saindo do meio
        painter.drawLine(QPointF(12, 3), QPointF(12, 21));
        painter.drawLine(QPointF(3, 12), QPointF(21, 12));
        const QPolygonF up {{9, 6}, {12, 3}, {15, 6}};
        const QPolygonF down {{9, 18}, {12, 21}, {15, 18}};
        const QPolygonF left {{6, 9}, {3, 12}, {6, 15}};
        const QPolygonF right {{18, 9}, {21, 12}, {18, 15}};
        for (const QPolygonF &arrow : {up, down, left, right}) {
            painter.drawPolyline(arrow);
        }
        break;
    }
    case Tool::Crop:
        painter.drawPolyline(QPolygonF {{7, 3}, {7, 17}, {21, 17}});
        painter.drawPolyline(QPolygonF {{3, 7}, {17, 7}, {17, 21}});
        break;
    case Tool::Marquee:
        dashed(painter, ink);
        painter.drawRect(QRectF(4, 5, 16, 14));
        break;
    case Tool::EllipseMarquee:
        dashed(painter, ink);
        painter.drawEllipse(QRectF(4, 5, 16, 14));
        break;
    case Tool::Lasso:
        dashed(painter, ink);
        painter.drawEllipse(QRectF(4, 4, 16, 11));
        painter.setPen(line);
        painter.drawLine(QPointF(8, 14), QPointF(7, 20));
        break;
    case Tool::Picker:
        painter.drawLine(QPointF(5, 19), QPointF(14, 10));
        painter.setBrush(ink);
        painter.drawEllipse(QRectF(13, 5, 6, 6));
        break;
    case Tool::Brush: {
        painter.drawLine(QPointF(19, 4), QPointF(11, 12));
        QPainterPath tip;
        tip.moveTo(11, 11);
        tip.cubicTo(5, 11, 7, 17, 4, 20);
        tip.cubicTo(9, 20, 13, 18, 13, 13);
        tip.closeSubpath();
        painter.setBrush(ink);
        painter.drawPath(tip);
        break;
    }
    case Tool::Pencil: {
        QPolygonF body {{17, 3}, {21, 7}, {9, 19}, {4, 20}, {5, 15}};
        painter.drawPolygon(body);
        painter.drawLine(QPointF(14, 6), QPointF(18, 10));
        break;
    }
    case Tool::Eraser: {
        QPolygonF block {{14, 4}, {21, 11}, {12, 20}, {5, 13}};
        painter.drawPolygon(block);
        painter.setBrush(ink);
        painter.drawPolygon(QPolygonF {{9, 16}, {12, 20}, {5, 13}, {8, 10}});
        painter.drawLine(QPointF(12, 20), QPointF(20, 20));
        break;
    }
    case Tool::Fill: {
        QPolygonF bucket {{4, 11}, {11, 4}, {18, 11}, {11, 18}};
        painter.drawPolygon(bucket);
        painter.setBrush(ink);
        painter.drawEllipse(QRectF(17.5, 14, 3.5, 5));
        break;
    }
    case Tool::Gradient: {
        QLinearGradient fade(4, 0, 20, 0);
        fade.setColorAt(0, ink);
        fade.setColorAt(1, Qt::transparent);
        painter.setBrush(fade);
        painter.drawRect(QRectF(4, 5, 16, 14));
        break;
    }
    case Tool::Text: {
        QFont font = painter.font();
        font.setPixelSize(19);
        font.setBold(true);
        painter.setFont(font);
        painter.drawText(QRectF(0, 0, grid, grid), Qt::AlignCenter, QStringLiteral("T"));
        break;
    }
    case Tool::Line:
        painter.drawLine(QPointF(5, 19), QPointF(19, 5));
        break;
    case Tool::Rectangle:
        painter.drawRect(QRectF(4, 6, 16, 12));
        break;
    case Tool::Ellipse:
        painter.drawEllipse(QRectF(4, 5, 16, 14));
        break;
    case Tool::Hand: {
        painter.drawRoundedRect(QRectF(7, 11, 11, 10), 3, 3);
        for (const double x : {8.5, 11.5, 14.5}) {
            painter.drawLine(QPointF(x, 11), QPointF(x, 5));
        }
        painter.drawLine(QPointF(17.5, 12), QPointF(17.5, 7));
        painter.drawLine(QPointF(7, 16), QPointF(4, 12));
        break;
    }
    case Tool::Zoom:
        painter.drawEllipse(QRectF(4, 4, 11, 11));
        painter.drawLine(QPointF(13.5, 13.5), QPointF(20, 20));
        break;
    }
}

} // namespace

QIcon toolIcon(application::Tool tool, const QColor &ink)
{
    QPixmap pixmap(grid * scale, grid * scale);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(scale, scale);
    draw(painter, tool, ink);
    painter.end();
    pixmap.setDevicePixelRatio(scale);
    return {pixmap};
}

} // namespace click::ui
