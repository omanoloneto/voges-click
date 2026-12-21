#pragma once

#include "application/color_adjustment.h"
#include "application/floating_piece.h"
#include "application/mark_drag.h"
#include "application/open_pictures.h"
#include "application/paint_stroke.h"
#include "application/picture_history.h"
#include "application/tool_settings.h"
#include "application/workers.h"

#include <QFutureWatcher>
#include <QObject>
#include <QPoint>
#include <QPointF>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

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
        application::OpenPicture &picture, QObject *parent = nullptr);

    [[nodiscard]] const domain::Document &picture() const noexcept { return m_history->picture(); }
    [[nodiscard]] const application::PictureHistory &history() const noexcept { return *m_history; }
    // Outra figura na frente; o traço pela metade na anterior some.
    void show(application::OpenPicture &picture);

    // Vazia quando nada está selecionado.
    [[nodiscard]] const domain::Selection *selection() const noexcept
    {
        return m_picture->selection.get();
    }
    // O retângulo, a elipse ou o laço sendo arrastados, em pixels da figura; vazio sem arrastada.
    [[nodiscard]] const std::vector<domain::Point> &selectionDrag() const noexcept
    {
        return m_selectionDrag;
    }
    // Vazia tira a seleção.
    void select(std::optional<domain::Selection> selection);
    void selectAll();
    void deselect();
    void invertSelection();
    // Delete: o que está selecionado sai da camada.
    void deleteSelection();
    // Alt+Delete e Ctrl+Delete: a seleção, ou a camada inteira, coberta por uma das duas cores.
    void fillSelection(bool background);
    // As setas com a ferramenta de mover: a camada ativa anda em pixels inteiros.
    void nudge(int dx, int dy);

    // A caixa arrastada com a ferramenta de corte; vazia sem ela.
    [[nodiscard]] const std::optional<domain::PixelRect> &cropBox() const noexcept
    {
        return m_cropBox;
    }
    // Ctrl+T: levanta a seleção, ou a camada inteira, numa caixa que se move, estica e gira.
    void beginTransform();
    // A caixa da transformação livre; vazia sem ela.
    [[nodiscard]] const domain::FreeTransform *transform() const noexcept
    {
        return m_floating.has_value() ? &m_floating->transform() : nullptr;
    }

    // Enter: aplica a transformação livre ou corta a figura na caixa.
    void confirm();
    // Esc: desiste da transformação ou do corte; sem nenhum dos dois, tira a seleção.
    void cancel();

    // Guarda os pixels e a seleção em que os ajustes de cor vão trabalhar.
    [[nodiscard]] application::ColorAdjustment beginAdjustment();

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
    // a seleção, a arrastada que vai virar seleção ou a caixa de corte mudou
    void selectionChanged();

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
    // Guarda a peça onde está, como um passo do desfazer.
    void applyTransform();
    // A peça volta para onde estava, sem passo.
    void dropTransform();
    void showFloating(bool smooth);
    void startSelecting(QPointF at);
    // O quanto a camada andou desde o começo da arrastada; com Shift, só no eixo maior.
    [[nodiscard]] QPoint moveShift(QPointF at) const;
    // O ponto dentro da figura.
    [[nodiscard]] domain::Point clamped(QPointF at) const;
    void dragSelection(QPointF at);
    void endSelecting();
    void setSelection(std::shared_ptr<const domain::Selection> selection);
    void move(QPointF at, qreal pressure);
    void release();
    void cancelStroke();
    void showChange();

    CanvasView &m_canvas;
    application::Workers &m_workers;
    application::OpenPicture *m_picture;
    application::PictureHistory *m_history;
    std::optional<application::PaintStroke> m_stroke;
    std::optional<application::MarkDrag> m_markDrag;
    domain::Point m_markStart;
    std::optional<QPointF> m_pendingMark;
    std::vector<domain::Point> m_selectionDrag;
    // como a seleção arrastada junta com a de antes: Shift soma, Alt tira
    enum class Combine : std::uint8_t { Replace, Add, Subtract };
    Combine m_combine = Combine::Replace;
    bool m_selecting = false;
    std::optional<QPointF> m_moveStart;
    std::optional<domain::Point> m_cropStart;
    std::optional<domain::PixelRect> m_cropBox;
    std::optional<application::FloatingPiece> m_floating;
    bool m_floatingPending = false;
    QPoint m_moved;
    // a seleção que o traço em andamento respeita, viva até ele acabar
    std::shared_ptr<const domain::Selection> m_paintInside;
    application::ToolSettings m_tools;
    QFutureWatcher<std::optional<domain::Layer>> *m_filling = nullptr;
    const application::PictureHistory *m_fillingPicture = nullptr;
    std::uint64_t m_fillingRevision = 0;
};

} // namespace click::ui
