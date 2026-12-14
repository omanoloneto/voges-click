#include "application/tool_settings.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace click::application {

namespace {

domain::Rgba opaque(domain::Rgba color) noexcept
{
    color.a = 255;
    return color;
}

} // namespace

void ToolSettings::setSize(double size) noexcept
{
    m_size = std::clamp(size, minSize, maxSize);
}

void ToolSettings::stepSize(int direction) noexcept
{
    // ao menos 1 px por passo
    const double step = std::max(1.0, std::round(m_size * 0.1));
    setSize(m_size + direction * step);
}

void ToolSettings::setHardness(double hardness) noexcept
{
    m_hardness = std::clamp(hardness, 0.0, 1.0);
}

void ToolSettings::stepHardness(int direction) noexcept
{
    setHardness(std::round((m_hardness + direction * 0.25) * 4) / 4);
}

void ToolSettings::setOpacity(double opacity) noexcept
{
    m_opacity = std::clamp(opacity, minOpacity, 1.0);
}

void ToolSettings::setTolerance(int tolerance) noexcept
{
    m_tolerance = std::clamp(tolerance, 0, 255);
}

void ToolSettings::setForeground(domain::Rgba color) noexcept
{
    m_foreground = opaque(color);
}

void ToolSettings::setBackground(domain::Rgba color) noexcept
{
    m_background = opaque(color);
}

void ToolSettings::swapColors() noexcept
{
    std::swap(m_foreground, m_background);
}

void ToolSettings::resetColors() noexcept
{
    m_foreground = {.r = 0, .g = 0, .b = 0, .a = 255};
    m_background = {.r = 255, .g = 255, .b = 255, .a = 255};
}

std::optional<domain::Pen> ToolSettings::pen() const noexcept
{
    domain::PenKind kind = domain::PenKind::Brush;
    switch (m_tool) {
    case Tool::Brush:
        break;
    case Tool::Pencil:
        kind = domain::PenKind::Pencil;
        break;
    case Tool::Eraser:
        kind = domain::PenKind::Eraser;
        break;
    case Tool::Picker:
    case Tool::Fill:
        return std::nullopt;
    }
    domain::Rgba color = m_foreground;
    // o alfa da caneta é a força do traço inteiro
    color.a = static_cast<std::uint8_t>(std::lround(m_opacity * 255));
    return domain::Pen {.kind = kind, .color = color, .width = m_size, .hardness = m_hardness};
}

} // namespace click::application
