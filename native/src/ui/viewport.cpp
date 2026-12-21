#include "ui/viewport.h"

#include <algorithm>
#include <array>
#include <ranges>

namespace click::ui {

namespace {

// as paradas do 1.x
constexpr std::array zoomSteps {
    0.125, 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 3.0, 4.0, 6.0, 8.0, 12.0, 16.0, 24.0, 32.0};
constexpr double sameZoom = 1e-6;

// Onde a figura fica num eixo: no meio se cabe, senão sem deixar mais que a margem.
double placed(double origin, double picture, double view)
{
    if (picture + 2 * Viewport::margin <= view) {
        return (view - picture) / 2;
    }
    return std::clamp(origin, view - picture - Viewport::margin, Viewport::margin);
}

} // namespace

std::optional<double> Viewport::nextZoom(double zoom, int direction)
{
    if (direction > 0) {
        for (const double step : zoomSteps) {
            if (step > zoom + sameZoom) {
                return step;
            }
        }
        return std::nullopt;
    }
    for (const double step : zoomSteps | std::views::reverse) {
        if (step < zoom - sameZoom) {
            return step;
        }
    }
    return std::nullopt;
}

double Viewport::clampZoom(double zoom)
{
    return std::clamp(zoom, minZoom, maxZoom);
}

void Viewport::setPicture(int width, int height)
{
    m_pictureWidth = std::max(1, width);
    m_pictureHeight = std::max(1, height);
    fit();
}

void Viewport::setView(double width, double height)
{
    const domain::Point middle = toPicture({.x = m_viewWidth / 2, .y = m_viewHeight / 2});
    m_viewWidth = std::max(1.0, width);
    m_viewHeight = std::max(1.0, height);
    // A folha inicial chega antes do layout, quando a vista ainda mede 1 × 1.
    if (m_fitted) {
        fit();
        return;
    }
    m_origin = {
        .x = m_viewWidth / 2 - middle.x * m_zoom, .y = m_viewHeight / 2 - middle.y * m_zoom};
    keepInside();
}

double Viewport::fittingZoom() const
{
    const double roomX = std::max(1.0, m_viewWidth - margin * 2);
    const double roomY = std::max(1.0, m_viewHeight - margin * 2);
    return clampZoom(std::min(roomX / m_pictureWidth, roomY / m_pictureHeight));
}

void Viewport::fit()
{
    m_fitted = true;
    m_zoom = fittingZoom();
    keepInside();
}

void Viewport::zoomAt(double zoom, domain::Point anchor)
{
    m_fitted = false;
    const domain::Point under = toPicture(anchor);
    m_zoom = clampZoom(zoom);
    m_origin = {.x = anchor.x - under.x * m_zoom, .y = anchor.y - under.y * m_zoom};
    keepInside();
}

void Viewport::panBy(domain::Point delta)
{
    m_fitted = false;
    m_origin = m_origin + delta;
    keepInside();
}

domain::Point Viewport::toPicture(domain::Point view) const noexcept
{
    return {.x = (view.x - m_origin.x) / m_zoom, .y = (view.y - m_origin.y) / m_zoom};
}

domain::Point Viewport::toView(domain::Point picture) const noexcept
{
    return {.x = m_origin.x + picture.x * m_zoom, .y = m_origin.y + picture.y * m_zoom};
}

domain::Rect Viewport::visiblePicture() const
{
    const domain::Point from = toPicture({});
    const domain::Point to = toPicture({.x = m_viewWidth, .y = m_viewHeight});
    return {.left = std::max(0.0, from.x),
        .top = std::max(0.0, from.y),
        .right = std::min(static_cast<double>(m_pictureWidth), to.x),
        .bottom = std::min(static_cast<double>(m_pictureHeight), to.y)};
}

void Viewport::keepInside()
{
    m_origin = {.x = placed(m_origin.x, m_pictureWidth * m_zoom, m_viewWidth),
        .y = placed(m_origin.y, m_pictureHeight * m_zoom, m_viewHeight)};
}

} // namespace click::ui
