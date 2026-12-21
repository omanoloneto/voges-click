#pragma once

#include "domain/color.h"

#include <QDockWidget>

#include <vector>

class QToolButton;

namespace click::ui {

class PictureEditor;
class Prompts;

// As duas cores e as cores prontas do 1.x: um clique numa pronta a faz a cor da frente, um clique
// direito a de fundo; um clique numa das duas abre o seletor de cores do sistema.
class ColorPanel final : public QDockWidget {
    Q_OBJECT

public:
    // editor e prompts são de quem chama e precisam viver mais que o painel.
    ColorPanel(PictureEditor &editor, Prompts &prompts, QWidget *parent = nullptr);

protected:
    void changeEvent(QEvent *event) override;

private:
    void refresh();
    void retranslate();
    void chooseColor(bool background);
    void setColor(domain::Rgba color, bool background);

    PictureEditor &m_editor;
    Prompts &m_prompts;
    QToolButton *m_foreground = nullptr;
    QToolButton *m_background = nullptr;
    QToolButton *m_swap = nullptr;
    std::vector<QToolButton *> m_swatches;
};

} // namespace click::ui
