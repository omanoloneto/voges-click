#include "ui/layer_delegate.h"

#include "ui/editor_style.h"
#include "ui/picture_editor.h"

#include <QImage>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cstdint>
#include <ranges>

namespace click::ui {

namespace {

constexpr int eyeWidth = 40;
constexpr int previewWidth = 44;
constexpr int previewHeight = 32;

QRect eyeRect(const QRect &row)
{
    return {row.left(), row.top(), eyeWidth, row.height()};
}

QRect nameRect(const QRect &row)
{
    return row.adjusted(eyeWidth + previewWidth + 10, 0, -12, 0);
}

void drawEye(QPainter &painter, const QRect &area, bool visible, const QColor &ink)
{
    painter.save();
    painter.translate(area.center());
    painter.setPen(QPen(ink, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    QPainterPath lid(QPointF(-8, 0));
    lid.cubicTo(-4, -7, 4, -7, 8, 0);
    lid.cubicTo(4, 7, -4, 7, -8, 0);
    painter.drawPath(lid);
    if (visible) {
        painter.setBrush(ink);
        painter.drawEllipse(QPointF(0, 0), 1.6, 1.6);
    } else {
        painter.drawLine(-7, -7, 7, 7);
    }
    painter.restore();
}

// A posição de uma camada pode ficar muito além dos limites da folha.
std::int64_t sampleAt(int position, int size, int extent, int offset)
{
    const std::int64_t center = 2LL * position + 1;
    return center * extent / (2LL * size) - offset;
}

// Só para as linhas à vista. Amostrar no tamanho da miniatura evita montar uma cópia da
// camada inteira e mostra a posição dela no documento, inclusive quando ultrapassa a folha.
QImage preview(const domain::Document &picture, const domain::Layer &layer)
{
    const QSize size = QSize(picture.width(), picture.height())
                           .scaled(previewWidth * 2, previewHeight * 2, Qt::KeepAspectRatio)
                           .expandedTo({1, 1});
    QImage sample(size, QImage::Format_ARGB32);
    sample.fill(Qt::transparent);
    for (int y = 0; y < size.height(); ++y) {
        const auto sourceY = sampleAt(y, size.height(), picture.height(), layer.offsetY);
        if (sourceY < 0 || sourceY >= layer.pixels.height()) {
            continue;
        }
        for (int x = 0; x < size.width(); ++x) {
            const auto sourceX = sampleAt(x, size.width(), picture.width(), layer.offsetX);
            if (sourceX >= 0 && sourceX < layer.pixels.width()) {
                const domain::Rgba color =
                    layer.pixels.pixel(static_cast<int>(sourceX), static_cast<int>(sourceY));
                sample.setPixel(x, y, qRgba(color.r, color.g, color.b, color.a));
            }
        }
    }
    return sample;
}

void drawPreview(QPainter &painter, const QRect &row, const QImage &sample)
{
    QRectF frame(row.left() + eyeWidth, 0, sample.width() / 2.0, sample.height() / 2.0);
    frame.moveCenter(QPointF(row.left() + eyeWidth + previewWidth / 2.0, row.center().y()));
    QPainterPath mask;
    mask.addRoundedRect(frame, 3, 3);
    painter.save();
    painter.setClipPath(mask, Qt::IntersectClip);
    painter.fillRect(frame, QColor(210, 210, 214));
    constexpr int cell = 4;
    for (int y = 0; y < frame.height(); y += cell) {
        for (int x = y % (2 * cell); x < frame.width(); x += 2 * cell) {
            painter.fillRect(QRectF(frame.x() + x, frame.y() + y, cell, cell), Qt::white);
        }
    }
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(frame, sample);
    painter.restore();
    painter.setPen(QColor(0, 0, 0, 55));
    painter.drawPath(mask);
}

} // namespace

LayerDelegate::LayerDelegate(const PictureEditor &editor, QObject *parent)
    : QStyledItemDelegate(parent)
    , m_editor(editor)
{
}

QSize LayerDelegate::sizeHint(
    const QStyleOptionViewItem &option, const QModelIndex & /*index*/) const
{
    return {160, std::max(48, option.fontMetrics.height() + 16)};
}

void LayerDelegate::paint(
    QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    const EditorColors colors = editorColors();
    const bool selected = option.state.testFlag(QStyle::State_Selected);
    const bool visible = index.data(Qt::CheckStateRole).toInt() == Qt::Checked;
    const QRect row = option.rect;
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    if (selected) {
        painter->fillRect(row, colors.selected);
        painter->fillRect(row.left(), row.top(), 3, row.height(), colors.accent);
    } else if (option.state.testFlag(QStyle::State_MouseOver)) {
        painter->fillRect(row, colors.hover);
    }
    drawEye(*painter, eyeRect(row), visible, visible ? colors.text : colors.secondary);
    const domain::Document &picture = m_editor.picture();
    const int id = index.data(Qt::UserRole).toInt();
    const auto &layers = picture.layers();
    const auto layer = std::ranges::find(layers, id, &domain::Layer::id);
    if (layer != layers.end()) {
        drawPreview(*painter, row, preview(picture, *layer));
    }

    QFont font = option.font;
    if (selected) {
        font.setWeight(QFont::DemiBold);
    }
    painter->setFont(font);
    painter->setPen(visible ? colors.text : colors.secondary);
    const QRect label = nameRect(row);
    const QString name = index.data().toString();
    const QString text =
        name.isEmpty() ? tr("Layer %1").arg(index.model()->rowCount() - index.row()) : name;
    painter->drawText(label, Qt::AlignVCenter | Qt::AlignLeft,
        painter->fontMetrics().elidedText(text, Qt::ElideRight, label.width()));
    painter->restore();
}

void LayerDelegate::updateEditorGeometry(
    QWidget *editor, const QStyleOptionViewItem &option, const QModelIndex & /*index*/) const
{
    editor->setGeometry(nameRect(option.rect));
}

bool LayerDelegate::editorEvent(QEvent *event, QAbstractItemModel *model,
    const QStyleOptionViewItem &option, const QModelIndex &index)
{
    const auto *mouse = dynamic_cast<QMouseEvent *>(event);
    if (mouse == nullptr) {
        return QStyledItemDelegate::editorEvent(event, model, option, index);
    }
    if (mouse->button() != Qt::LeftButton
        || !eyeRect(option.rect).contains(mouse->position().toPoint())) {
        return false;
    }
    if (event->type() != QEvent::MouseButtonRelease) {
        return true;
    }
    const bool visible = index.data(Qt::CheckStateRole).toInt() == Qt::Checked;
    return model->setData(index, visible ? Qt::Unchecked : Qt::Checked, Qt::CheckStateRole);
}

} // namespace click::ui
