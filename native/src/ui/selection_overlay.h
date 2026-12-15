#pragma once

#include "domain/selection.h"

#include <QWidget>

#include <vector>

class QTimer;

namespace click::ui {

class CanvasView;
class PictureEditor;

// A borda tracejada da seleção e da arrastada que vai virar seleção, por cima do canvas. Não
// pega o mouse: tudo passa para o canvas embaixo.
class SelectionOverlay final : public QWidget {
    Q_OBJECT

public:
    // canvas é o pai; editor precisa viver mais que a camada.
    SelectionOverlay(CanvasView &canvas, const PictureEditor &editor);

    bool eventFilter(QObject *watched, QEvent *event) override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void selectionChanged();

    CanvasView &m_canvas;
    const PictureEditor &m_editor;
    std::vector<domain::Selection::Segment> m_outline;
    QTimer *m_march = nullptr;
    int m_dashOffset = 0;
};

} // namespace click::ui
