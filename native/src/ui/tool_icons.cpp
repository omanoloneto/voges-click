#include "ui/tool_icons.h"

#include "ui/editor_style.h"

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

void drawHand(QPainter &painter)
{
    QPainterPath hand(QPointF(7, 13));
    hand.lineTo(7, 6);
    hand.cubicTo(7, 4, 10, 4, 10, 6);
    hand.lineTo(10, 4);
    hand.cubicTo(10, 2, 13, 2, 13, 4);
    hand.lineTo(13, 5.5);
    hand.cubicTo(13, 3.5, 16, 3.5, 16, 5.5);
    hand.lineTo(16, 8);
    hand.cubicTo(16, 6, 19, 6, 19, 8);
    hand.lineTo(19, 14);
    hand.cubicTo(19, 18, 17, 21, 13, 21);
    hand.cubicTo(9, 21, 8, 20, 6, 17);
    hand.lineTo(3, 12);
    hand.cubicTo(2, 10, 4, 9, 5.5, 11);
    hand.closeSubpath();
    painter.drawPath(hand);
    painter.drawLine(10, 6, 10, 11);
    painter.drawLine(13, 5, 13, 11);
    painter.drawLine(16, 8, 16, 12);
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
    case Tool::Lasso: {
        QPainterPath loop(QPointF(7, 17));
        loop.cubicTo(-2, 13, 5, 3, 14, 4);
        loop.cubicTo(24, 5, 23, 16, 11, 17);
        loop.cubicTo(5, 18, 5, 12, 9, 13);
        loop.cubicTo(13, 14, 8, 21, 14, 21);
        painter.drawPath(loop);
        break;
    }
    case Tool::Picker:
        painter.drawPolygon(QPolygonF {{12, 8}, {4, 16}, {3, 21}, {8, 20}, {16, 12}});
        painter.drawLine(10, 6, 18, 14);
        painter.setBrush(ink);
        painter.drawLine(14, 10, 18, 6);
        painter.drawEllipse(QRectF(15.5, 3, 5.5, 5.5));
        break;
    case Tool::Brush: {
        QPainterPath handle(QPointF(9, 12));
        handle.lineTo(18, 3.5);
        handle.cubicTo(20, 1.5, 22.5, 4, 20.5, 6);
        handle.lineTo(12, 15);
        painter.drawPath(handle);
        QPainterPath tip(QPointF(9, 12));
        tip.cubicTo(4, 12, 6, 18, 3, 20);
        tip.cubicTo(9, 21, 12, 19, 12, 15);
        tip.closeSubpath();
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
        QPolygonF block {{14, 4}, {21, 11}, {12, 20}, {8, 20}, {3, 15}};
        painter.drawPolygon(block);
        painter.drawLine(7, 11, 14, 18);
        painter.drawLine(QPointF(12, 20), QPointF(20, 20));
        break;
    }
    case Tool::Fill: {
        QPolygonF bucket {{3, 12}, {11, 4}, {19, 12}, {11, 20}};
        painter.drawPolygon(bucket);
        painter.drawLine(4, 12, 18, 12);
        painter.drawLine(5, 3, 11, 9);
        QPainterPath drop(QPointF(20, 15));
        drop.cubicTo(14, 22, 26, 22, 20, 15);
        painter.setBrush(ink);
        painter.drawPath(drop);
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
    case Tool::Text:
        painter.drawPolyline(QPolygonF {{4, 8}, {4, 5}, {20, 5}, {20, 8}});
        painter.drawLine(12, 5, 12, 20);
        painter.drawLine(8, 20, 16, 20);
        break;
    case Tool::Line:
        painter.drawLine(QPointF(5, 19), QPointF(19, 5));
        break;
    case Tool::Rectangle:
        painter.drawRect(QRectF(4, 6, 16, 12));
        break;
    case Tool::Ellipse:
        painter.drawEllipse(QRectF(4, 5, 16, 14));
        break;
    case Tool::Hand:
        drawHand(painter);
        break;
    case Tool::Zoom:
        painter.drawEllipse(QRectF(3, 3, 13, 13));
        painter.drawLine(QPointF(14, 14), QPointF(21, 21));
        break;
    }
}

void draw(QPainter &painter, Symbol symbol, const QColor &ink)
{
    painter.setPen(QPen(ink, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    switch (symbol) {
    case Symbol::Close:
        painter.drawLine(6, 6, 18, 18);
        painter.drawLine(6, 18, 18, 6);
        break;
    case Symbol::Swap:
        painter.drawPolyline(QPolygonF {{4, 8}, {20, 8}, {16, 4}});
        painter.drawPolyline(QPolygonF {{20, 16}, {4, 16}, {8, 20}});
        break;
    case Symbol::Undo:
    case Symbol::Redo: {
        if (symbol == Symbol::Redo) {
            painter.translate(grid, 0);
            painter.scale(-1, 1);
        }
        painter.drawPolyline(QPolygonF {{9, 5}, {4, 10}, {9, 15}});
        QPainterPath curve(QPointF(4, 10));
        curve.lineTo(12, 10);
        curve.cubicTo(18, 10, 20, 13, 20, 19);
        painter.drawPath(curve);
        break;
    }
    case Symbol::Plus:
        painter.drawLine(12, 4, 12, 20);
        [[fallthrough]];
    case Symbol::Minus:
        painter.drawLine(4, 12, 20, 12);
        break;
    case Symbol::Fit:
        for (int corner = 0; corner < 4; ++corner) {
            painter.drawPolyline(QPolygonF {{3, 9}, {3, 3}, {9, 3}});
            painter.translate(grid, 0);
            painter.rotate(90);
        }
        painter.drawRect(QRectF(7, 8, 10, 8));
        break;
    case Symbol::Duplicate:
        painter.drawRoundedRect(QRectF(8, 8, 12, 12), 2, 2);
        painter.drawPolyline(QPolygonF {{4, 15}, {4, 4}, {15, 4}});
        break;
    case Symbol::Up:
    case Symbol::Down:
        if (symbol == Symbol::Down) {
            painter.translate(0, grid);
            painter.scale(1, -1);
        }
        painter.drawLine(12, 4, 12, 20);
        painter.drawPolyline(QPolygonF {{6, 10}, {12, 4}, {18, 10}});
        break;
    case Symbol::Merge:
        painter.drawLine(12, 3, 12, 15);
        painter.drawPolyline(QPolygonF {{7, 10}, {12, 15}, {17, 10}});
        painter.drawLine(4, 20, 20, 20);
        break;
    case Symbol::Delete:
        painter.drawLine(3, 6, 21, 6);
        painter.drawLine(9, 3, 15, 3);
        painter.drawPolyline(QPolygonF {{5, 6}, {6, 21}, {18, 21}, {19, 6}});
        painter.drawLine(10, 10, 10, 17);
        painter.drawLine(14, 10, 14, 17);
        break;
    case Symbol::Size:
        painter.drawRoundedRect(QRectF(2, 5, 20, 14), 2, 2);
        painter.drawPolyline(QPolygonF {{7, 12}, {7, 9}, {10, 9}});
        painter.drawPolyline(QPolygonF {{14, 15}, {17, 15}, {17, 12}});
        break;
    }
}

template <typename Kind>
QIcon makeIcon(Kind kind, const QColor &ink)
{
    QPixmap pixmap(grid * scale, grid * scale);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(scale, scale);
    draw(painter, kind, ink);
    painter.end();
    pixmap.setDevicePixelRatio(scale);
    return {pixmap};
}

} // namespace

QIcon toolIcon(application::Tool tool, const QColor &ink)
{
    return makeIcon(tool, ink);
}

QIcon editorIcon(Symbol symbol)
{
    return makeIcon(symbol, editorColors().text);
}

} // namespace click::ui
