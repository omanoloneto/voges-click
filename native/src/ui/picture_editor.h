#pragma once

#include "application/mark_drag.h"
#include "application/paint_stroke.h"
#include "application/picture_history.h"
#include "application/tool_settings.h"
#include "application/workers.h"

#include <QFutureWatcher>
#include <QObject>
#include <QPointF>

#include <cstdint>
#include <functional>
#include <optional>

namespace click::ui {

class CanvasView;

// Liga o canvas à figura: o que a caneta faz vira traço, e o que muda na
// figura volta para o canvas. Guarda a ferramenta escolhida.
class PictureEditor final : public QObject {
    Q_OBJECT

public:
    // canvas, workers e picture são de quem chama; canvas e workers precisam viver mais que o
    // editor, e picture até a próxima chamada de show.
    PictureEditor(CanvasView &canvas, application::Workers &workers,
        application::PictureHistory &picture, QObject *parent = nullptr);

    [[nodiscard]] const domain::Document &picture() const noexcept { return m_history->picture(); }
    [[nodiscard]] const application::PictureHistory &history() const noexcept { return *m_history; }
    // Outra figura na frente; o traço pela metade na anterior some.
    void show(application::PictureHistory &picture);

    // Id que não é de nenhuma camada é ignorado.
    void setActiveLayer(int id);
    // Os tiques seguidos de um controle deslizante contam como um passo só do desfazer.
    void setActiveLayerOpacity(double opacity);
    // Um comando de application/layer_commands; o que mudou vai para o canvas.
    void apply(const std::function<bool(application::PictureHistory &)> &command);

    [[nodiscard]] const application::ToolSettings &tools() const noexcept { return m_tools; }
    void changeTools(const std::function<void(application::ToolSettings &)> &change);

    [[nodiscard]] bool canUndo() const noexcept;
    [[nodiscard]] bool canRedo() const noexcept;
    void undo();
    void redo();

    [[nodiscard]] bool isDirty() const noexcept { return m_history->isDirty(); }

    // Falso enquanto o balde ainda calcula a área.
    [[nodiscard]] bool isIdle() const noexcept;

Q_SIGNALS:
    // a figura, o histórico ou a camada ativa mudou
    void historyChanged();
    // a ferramenta, as opções dela ou as cores mudaram
    void toolsChanged();
    // um clique com a ferramenta de texto, em pixels da figura
    void textRequested(QPointF picturePoint);

private:
    void press(QPointF at, qreal pressure);
    // Alt pega a cor de fundo, como no 1.x.
    void pick(QPointF at);
    // Fora da thread da interface; o que mudar na figura enquanto isso cancela o balde.
    void fill(QPointF at);
    void showFilled();
    // A forma ou o degradê do começo da arrastada até end, com Shift preso nos ângulos.
    [[nodiscard]] application::Mark markTo(QPointF end) const;
    // Os movimentos chegam mais rápido que um degradê grande se pinta: vale só o último.
    void drawPendingMark();
    void move(QPointF at, qreal pressure);
    void release();
    void cancelStroke();
    void showChange();

    CanvasView &m_canvas;
    application::Workers &m_workers;
    application::PictureHistory *m_history;
    std::optional<application::PaintStroke> m_stroke;
    std::optional<application::MarkDrag> m_markDrag;
    domain::Point m_markStart;
    std::optional<QPointF> m_pendingMark;
    application::ToolSettings m_tools;
    QFutureWatcher<std::optional<domain::Layer>> *m_filling = nullptr;
    const application::PictureHistory *m_fillingPicture = nullptr;
    std::uint64_t m_fillingRevision = 0;
};

} // namespace click::ui
