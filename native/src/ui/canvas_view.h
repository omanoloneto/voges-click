#pragma once

#include "domain/document.h"
#include "domain/pixel_rect.h"
#include "ui/viewport.h"

#include <QCursor>
#include <QPointF>
#include <QRhiWidget>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>

namespace click::ui {

// O canvas: mostra a figura na GPU, com zoom e pan, e avisa o que a caneta faz
// em pixels da figura. Cada tile de cada camada é uma textura, enviada uma vez e
// de novo só quando o tile muda; a GPU compõe as camadas com a opacidade e o
// modo de cada uma.
class CanvasView final : public QRhiWidget {
    Q_OBJECT

public:
    explicit CanvasView(QWidget *parent = nullptr);
    ~CanvasView() override;

    CanvasView(const CanvasView &) = delete;
    CanvasView &operator=(const CanvasView &) = delete;

    // Figura nova: ela aparece inteira.
    void showPicture(const domain::Document &picture);
    // A mesma figura mudou: só os tiles que não são mais os mesmos vão de novo para a GPU.
    void updatePicture(const domain::Document &picture);

    // Falso enquanto a tela ainda mostra uma figura anterior: uma figura
    // grande vai para a GPU em alguns quadros.
    [[nodiscard]] bool isUpToDate() const noexcept { return !m_changed; }

    [[nodiscard]] double zoom() const noexcept { return m_viewport.zoom(); }
    // O zoom e o lugar da figura, para voltar a eles quando ela voltar para a frente.
    [[nodiscard]] const Viewport &viewport() const noexcept { return m_viewport; }
    // Precisa ser de uma figura do mesmo tamanho da mostrada.
    void restoreViewport(const Viewport &viewport);
    void stepZoom(int direction);
    void setZoom(double zoom);
    void fitPicture();
    void actualSize();
    // Leva a vista a mostrar o ponto da figura no meio dela.
    void centerOn(QPointF picturePoint);

    // O que o botão esquerdo faz quando não pinta: arrastar a figura ou mudar o zoom.
    enum class Navigation : std::uint8_t { None, Hand, Zoom };
    void setNavigation(Navigation navigation);
    // O cursor sobre a figura quando nada está sendo arrastado.
    void setRestingCursor(const QCursor &cursor);

Q_SIGNALS:
    // pressure de 0 a 1; mouse e trackpad dão 1
    void penPressed(QPointF picturePoint, qreal pressure);
    void penMoved(QPointF picturePoint, qreal pressure);
    void penReleased();
    void zoomChanged(double zoom);
    // o zoom ou o lugar da figura mudou
    void viewChanged();
    // uma seta, em pixels da figura: 1, ou 10 com Shift
    void nudgeRequested(int dx, int dy);
    // Enter aplica o corte ou a transformação, Esc desiste
    void confirmRequested();
    void cancelRequested();
    // um quadro foi para a tela
    void frameShown();

protected:
    void initialize(QRhiCommandBuffer *commands) override;
    void render(QRhiCommandBuffer *commands) override;
    void releaseResources() override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void tabletEvent(QTabletEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    bool event(QEvent *event) override;

private:
    struct Gpu;

    void viewMoved();
    // a matriz que leva pixels da figura à tela, o tamanho do alvo e o do xadrez
    [[nodiscard]] std::array<float, 20> viewUniform(QSize pixels, double ratio) const;
    [[nodiscard]] QPointF toPicture(QPointF viewPoint) const;
    void startPan(QPointF at);
    void panTo(QPointF at);
    void showRestingCursor();
    // Um clique da ferramenta de zoom: mais perto, ou mais longe com Alt, em volta do ponto.
    void zoomClick(QPointF at, Qt::KeyboardModifiers keys);

    std::unique_ptr<Gpu> m_gpu;
    std::optional<domain::Document> m_picture;
    Viewport m_viewport;
    bool m_changed = false;
    bool m_spaceHeld = false;
    bool m_panning = false;
    bool m_drawing = false;
    Navigation m_navigation = Navigation::None;
    QCursor m_restingCursor;
    QPointF m_panFrom;
};

} // namespace click::ui
