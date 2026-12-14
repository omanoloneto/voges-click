#pragma once

#include "application/paint_stroke.h"
#include "application/picture_history.h"
#include "application/workers.h"
#include "domain/pen_stroke.h"

#include <QObject>
#include <QPointF>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

namespace click::ui {

class CanvasView;

// Liga o canvas à figura: o que a caneta faz vira traço, e o que muda na
// figura volta para o canvas. Guarda a ferramenta escolhida.
class PictureEditor final : public QObject {
    Q_OBJECT

public:
    // As medidas do 1.x.
    static constexpr double minSize = 1;
    static constexpr double maxSize = 1000;

    // canvas e workers são de quem chama e precisam viver mais que o editor.
    PictureEditor(CanvasView &canvas, application::Workers &workers, domain::Document picture,
        QObject *parent = nullptr);

    [[nodiscard]] const domain::Document &picture() const noexcept { return m_history->picture(); }
    [[nodiscard]] const application::PictureHistory &history() const noexcept { return *m_history; }
    // Figura nova ou aberta: o histórico da anterior vai embora.
    void open(domain::Document picture);

    // Id que não é de nenhuma camada é ignorado.
    void setActiveLayer(int id);
    // Os tiques seguidos de um controle deslizante contam como um passo só do desfazer.
    void setActiveLayerOpacity(double opacity);
    // Um comando de application/layer_commands; o que mudou vai para o canvas.
    void apply(const std::function<bool(application::PictureHistory &)> &command);

    [[nodiscard]] const domain::Pen &pen() const noexcept { return m_pen; }
    void setTool(domain::PenKind kind);
    void setSize(double size);
    void setHardness(double hardness);
    // Maior ou menor em passos, como os colchetes do 1.x.
    void stepSize(int direction);
    void stepHardness(int direction);

    [[nodiscard]] bool canUndo() const noexcept;
    [[nodiscard]] bool canRedo() const noexcept;
    void undo();
    void redo();

    [[nodiscard]] bool isDirty() const noexcept { return m_history->isDirty(); }
    [[nodiscard]] std::uint64_t revision() const noexcept { return m_history->revision(); }
    // O arquivo gravado tem a figura dessa revisão: se ela mudou desde então, continua por salvar.
    void markSaved(std::uint64_t revision);

Q_SIGNALS:
    // a figura, o histórico ou a camada ativa mudou
    void historyChanged();
    void penChanged();

private:
    void press(QPointF at, qreal pressure);
    void move(QPointF at, qreal pressure);
    void release();
    void cancelStroke();
    void showChange();

    CanvasView &m_canvas;
    application::Workers &m_workers;
    std::unique_ptr<application::PictureHistory> m_history;
    std::optional<application::PaintStroke> m_stroke;
    domain::Pen m_pen;
};

} // namespace click::ui
