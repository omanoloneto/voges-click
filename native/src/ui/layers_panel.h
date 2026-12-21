#pragma once

#include <QDockWidget>

class QComboBox;
class QLabel;
class QListWidget;
class QListWidgetItem;
class QSlider;
class QToolBar;

namespace click::ui {

class PictureEditor;

// A pilha de camadas da figura, a de cima primeiro, como no 1.x: escolher a ativa, mostrar ou
// esconder, renomear com dois cliques, arrastar para outro lugar, opacidade e modo de mistura.
class LayersPanel final : public QDockWidget {
    Q_OBJECT

public:
    // editor é de quem chama e precisa viver mais que o painel.
    explicit LayersPanel(PictureEditor &editor, QWidget *parent = nullptr);

    // Os botões embaixo da lista: as mesmas ações do menu Camada.
    [[nodiscard]] QToolBar &buttons() const noexcept { return *m_buttons; }

protected:
    void changeEvent(QEvent *event) override;

private:
    void refresh();
    void retranslate();
    void itemChanged(QListWidgetItem *item);
    void rowMoved(int from, int to);
    [[nodiscard]] std::size_t stackIndexOf(int row) const;

    PictureEditor &m_editor;
    QListWidget *m_list = nullptr;
    QLabel *m_opacityLabel = nullptr;
    QSlider *m_opacity = nullptr;
    QLabel *m_opacityValue = nullptr;
    QComboBox *m_blend = nullptr;
    QToolBar *m_buttons = nullptr;
    bool m_refreshing = false;
};

} // namespace click::ui
