#pragma once

#include "application/color_adjustment.h"

#include <QDialog>
#include <QFutureWatcher>

#include <cstdint>
#include <expected>
#include <optional>

class QProgressBar;
class QPushButton;
class QSlider;
class QVBoxLayout;

namespace click::ui {

class CanvasView;
class PictureEditor;

// Uma prévia por vez. A próxima começa dos pixels originais e só a última pode ser aplicada.
class AdjustmentDialog final : public QDialog {
    Q_OBJECT

public:
    enum class Kind : std::uint8_t { BrightnessContrast, HueSaturation, Invert, Grayscale };

    AdjustmentDialog(Kind kind, CanvasView &canvas, PictureEditor &editor,
        application::Workers &workers, QWidget *parent);
    ~AdjustmentDialog() override;
    AdjustmentDialog(const AdjustmentDialog &) = delete;
    AdjustmentDialog &operator=(const AdjustmentDialog &) = delete;

    // Um ajuste sem controles só aparece se demora.
    void start();

    [[nodiscard]] const std::optional<domain::Layer> &preview() const noexcept { return m_preview; }

    void done(int result) override;

private:
    using Rendered = std::expected<domain::Layer, application::AdjustmentFailure>;

    QSlider *slider(QVBoxLayout &column, const QString &name, const QString &label, int limit);
    void showAtSide();
    void requestPreview();
    void render(const domain::ColorMatrix &matrix);
    void ready();

    Kind m_kind;
    CanvasView &m_canvas;
    PictureEditor &m_editor;
    application::Workers &m_workers;
    application::ColorAdjustment m_adjustment;
    QSlider *m_first = nullptr;
    QSlider *m_second = nullptr;
    QPushButton *m_apply = nullptr;
    QProgressBar *m_progress;
    QFutureWatcher<Rendered> *m_rendering;
    bool m_busy = false;
    bool m_applying = false;
    bool m_closed = false;
    std::optional<domain::ColorMatrix> m_pending;
    std::optional<domain::Layer> m_preview;
};

} // namespace click::ui
