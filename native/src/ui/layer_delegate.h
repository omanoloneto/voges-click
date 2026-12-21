#pragma once

#include <QStyledItemDelegate>

namespace click::ui {

class PictureEditor;

// Mantém a edição de nomes e a navegação por teclado da lista. O olho é a caixa de seleção.
class LayerDelegate final : public QStyledItemDelegate {
    Q_OBJECT

public:
    // O editor precisa viver mais que a lista.
    LayerDelegate(const PictureEditor &editor, QObject *parent);

    [[nodiscard]] QSize sizeHint(
        const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    void paint(QPainter *painter, const QStyleOptionViewItem &option,
        const QModelIndex &index) const override;
    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
        const QModelIndex &index) const override;

protected:
    bool editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option,
        const QModelIndex &index) override;

private:
    const PictureEditor &m_editor;
};

} // namespace click::ui
