#pragma once

#include <QColor>
#include <QString>

class QDockWidget;

namespace click::ui {

struct EditorColors {
    QColor panel;
    QColor canvas;
    QColor well;
    QColor control;
    QColor edge;
    QColor hover;
    QColor text;
    QColor secondary;
    QColor accent;
    QColor selected;
};

// O tema acompanha a aparência do sistema sem alterar menus e diálogos nativos.
[[nodiscard]] EditorColors editorColors();
[[nodiscard]] QString editorStyleSheet(const EditorColors &colors);

// Cabeçalho que acompanha o título traduzido e deixa o arraste com o próprio dock.
void setPanelHeader(QDockWidget &panel);

} // namespace click::ui
