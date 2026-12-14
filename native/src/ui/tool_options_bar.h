#pragma once

#include <QToolBar>

class QCheckBox;
class QLabel;
class QSpinBox;

namespace click::ui {

class PictureEditor;

// As opções da ferramenta escolhida, em cima do canvas: tamanho, opacidade e dureza.
class ToolOptionsBar final : public QToolBar {
    Q_OBJECT

public:
    // editor é de quem chama e precisa viver mais que a barra.
    explicit ToolOptionsBar(PictureEditor &editor, QWidget *parent = nullptr);

protected:
    void changeEvent(QEvent *event) override;

private:
    void refresh();
    void retranslate();

    PictureEditor &m_editor;
    QLabel *m_sizeLabel = nullptr;
    QSpinBox *m_size = nullptr;
    QLabel *m_opacityLabel = nullptr;
    QSpinBox *m_opacity = nullptr;
    QLabel *m_hardnessLabel = nullptr;
    QSpinBox *m_hardness = nullptr;
    QLabel *m_toleranceLabel = nullptr;
    QSpinBox *m_tolerance = nullptr;
    QCheckBox *m_filled = nullptr;
    bool m_refreshing = false;
};

} // namespace click::ui
