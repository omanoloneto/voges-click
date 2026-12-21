#pragma once

#include "domain/geometry.h"

#include <optional>

namespace click::ui {

// Onde a figura aparece no canvas: o zoom e o lugar dela. A vista é medida em
// pixels lógicos da tela; a figura, nos pixels dela. Como no 1.x: a figura que
// cabe fica no meio; a que não cabe anda só até deixar a margem aparecendo.
class Viewport {
public:
    static constexpr double minZoom = 0.05;
    static constexpr double maxZoom = 32;
    // o espaço em volta da figura
    static constexpr double margin = 24;

    // A parada seguinte dos botões e atalhos de zoom, para cima (direction > 0)
    // ou para baixo; vazia depois da última.
    [[nodiscard]] static std::optional<double> nextZoom(double zoom, int direction);
    [[nodiscard]] static double clampZoom(double zoom);

    // Figura nova: ela aparece inteira.
    void setPicture(int width, int height);
    // Mantém a figura ajustada à vista até a pessoa escolher um zoom ou arrastar.
    // Depois, o meio da vista continua no mesmo lugar da figura.
    void setView(double width, double height);

    [[nodiscard]] double zoom() const noexcept { return m_zoom; }
    // O zoom em que a figura inteira cabe na vista, com a margem.
    [[nodiscard]] double fittingZoom() const;

    void fit();
    // Muda o zoom deixando o ponto anchor da vista sobre o mesmo pixel da figura.
    void zoomAt(double zoom, domain::Point anchor);
    // Arrastar: a figura anda delta pixels da vista.
    void panBy(domain::Point delta);

    [[nodiscard]] domain::Point toPicture(domain::Point view) const noexcept;
    [[nodiscard]] domain::Point toView(domain::Point picture) const noexcept;
    // Onde o canto de cima à esquerda da figura fica na vista.
    [[nodiscard]] domain::Point origin() const noexcept { return m_origin; }
    // A parte da figura que aparece na vista.
    [[nodiscard]] domain::Rect visiblePicture() const;

private:
    void keepInside();

    int m_pictureWidth = 1;
    int m_pictureHeight = 1;
    double m_viewWidth = 1;
    double m_viewHeight = 1;
    double m_zoom = 1;
    bool m_fitted = false;
    domain::Point m_origin;
};

} // namespace click::ui
