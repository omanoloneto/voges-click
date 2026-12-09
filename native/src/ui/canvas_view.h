#pragma once

#include "domain/document.h"
#include "domain/pixel_rect.h"
#include "ui/viewport.h"

#include <QPointF>
#include <QRhiWidget>

#include <memory>
#include <optional>

namespace click::ui {

// O canvas: mostra a figura na GPU, com zoom e pan, e avisa o que a caneta faz
// em pixels da figura. A composição das camadas é feita na CPU, tile a tile, e
// só os tiles de uma área que mudou são refeitos e enviados de novo.
class CanvasView final : public QRhiWidget {
    Q_OBJECT

public:
    explicit CanvasView(QWidget *parent = nullptr);
    ~CanvasView() override;

    CanvasView(const CanvasView &) = delete;
    CanvasView &operator=(const CanvasView &) = delete;

    // Figura nova: tudo é refeito e ela aparece inteira.
    void showPicture(const domain::Document &picture);
    // A mesma figura mudou em area; sem area, nada que aparece mudou.
    void updatePicture(const domain::Document &picture, std::optional<domain::PixelRect> area);

    [[nodiscard]] double zoom() const noexcept { return m_viewport.zoom(); }
    void stepZoom(int direction);
    void setZoom(double zoom);
    void fitPicture();
    void actualSize();
    // Leva a vista a mostrar o ponto da figura no meio dela.
    void centerOn(QPointF picturePoint);

Q_SIGNALS:
    // pressure de 0 a 1; mouse e trackpad dão 1
    void penPressed(QPointF picturePoint, qreal pressure);
    void penMoved(QPointF picturePoint, qreal pressure);
    void penReleased();
    void zoomChanged(double zoom);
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

    void markDirty(const domain::PixelRect &area);
    void viewMoved();
    [[nodiscard]] QPointF toPicture(QPointF viewPoint) const;
    void startPan(QPointF at);

    std::unique_ptr<Gpu> m_gpu;
    std::optional<domain::Document> m_picture;
    Viewport m_viewport;
    std::optional<domain::PixelRect> m_dirty;
    bool m_rebuild = false;
    bool m_spaceHeld = false;
    bool m_panning = false;
    bool m_drawing = false;
    QPointF m_panFrom;
};

} // namespace click::ui
