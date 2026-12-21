#pragma once

#include <QToolBar>

class QCheckBox;
class QLabel;
class QSpinBox;

namespace click::ui {

class PictureEditor;

// As opções da ferramenta escolhida, em cima do canvas.
class ToolOptionsBar final : public QToolBar {
    Q_OBJECT

public:
    // editor é de quem chama e precisa viver mais que a barra.
    explicit ToolOptionsBar(PictureEditor &editor, QWidget *parent = nullptr);
    void showTool(const QAction &action);

protected:
    void changeEvent(QEvent *event) override;

private:
    struct Field {
        QLabel *label;
        QSpinBox *value;
        QAction *group;
        void setAvailable(bool available) const;
    };

    [[nodiscard]] Field addField(
        const QString &name, int minimum, int maximum, const QString &suffix);
    void refresh();
    void retranslate();

    PictureEditor &m_editor;
    QLabel *m_icon;
    QLabel *m_name;
    Field m_size;
    Field m_opacity;
    Field m_hardness;
    Field m_tolerance;
    QAction *m_separator;
    QCheckBox *m_filled;
    QAction *m_fillOption;
    bool m_refreshing = false;
};

} // namespace click::ui
