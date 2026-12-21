#include "application/tool_settings.h"

#include <algorithm>
#include <array>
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

namespace {

struct Letter {
    char key;
    Tool tool;
};

// na ordem em que se revezam
constexpr std::array letters {
    Letter {.key = 'V', .tool = Tool::Move},
    Letter {.key = 'M', .tool = Tool::Marquee},
    Letter {.key = 'M', .tool = Tool::EllipseMarquee},
    Letter {.key = 'L', .tool = Tool::Lasso},
    Letter {.key = 'C', .tool = Tool::Crop},
    Letter {.key = 'I', .tool = Tool::Picker},
    Letter {.key = 'B', .tool = Tool::Brush},
    Letter {.key = 'B', .tool = Tool::Pencil},
    Letter {.key = 'E', .tool = Tool::Eraser},
    Letter {.key = 'G', .tool = Tool::Fill},
    Letter {.key = 'G', .tool = Tool::Gradient},
    Letter {.key = 'U', .tool = Tool::Line},
    Letter {.key = 'U', .tool = Tool::Rectangle},
    Letter {.key = 'U', .tool = Tool::Ellipse},
    Letter {.key = 'T', .tool = Tool::Text},
    Letter {.key = 'H', .tool = Tool::Hand},
    Letter {.key = 'Z', .tool = Tool::Zoom},
};

} // namespace

char keyOf(Tool tool) noexcept
{
    for (const Letter &letter : letters) {
        if (letter.tool == tool) {
            return letter.key;
        }
    }
    return ' ';
}

std::optional<Tool> toolForKey(char key, Tool current) noexcept
{
    std::optional<Tool> first;
    bool afterCurrent = false;
    for (const Letter &letter : letters) {
        if (letter.key != key) {
            continue;
        }
        if (afterCurrent) {
            return letter.tool;
        }
        if (!first.has_value()) {
            first = letter.tool;
        }
        afterCurrent = letter.tool == current;
    }
    return first;
}

std::optional<domain::ShapeKind> shapeOf(Tool tool) noexcept
{
    switch (tool) {
    case Tool::Line:
        return domain::ShapeKind::Line;
    case Tool::Rectangle:
        return domain::ShapeKind::Rectangle;
    case Tool::Ellipse:
        return domain::ShapeKind::Ellipse;
    default:
        return std::nullopt;
    }
}

void ToolSettings::setSize(double size) noexcept
{
    m_size = std::clamp(size, minSize, maxSize);
}

void ToolSettings::stepSize(int direction) noexcept
{
    // ao menos 1 px por passo
    const double step = std::max(1.0, std::round(m_size * 0.15));
    setSize(m_size + direction * step);
}

void ToolSettings::setHardness(double hardness) noexcept
{
    m_hardness = std::clamp(hardness, 0.0, 1.0);
}

void ToolSettings::stepHardness(int direction) noexcept
{
    setHardness(m_hardness + direction * 0.25);
}

bool ToolSettings::usesOpacity() const noexcept
{
    return pen().has_value() || shapeOf(m_tool).has_value() || m_tool == Tool::Fill
        || m_tool == Tool::Gradient;
}

bool ToolSettings::picksWithAlt() const noexcept
{
    return usesOpacity() && m_tool != Tool::Eraser;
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
    case Tool::Gradient:
    case Tool::Line:
    case Tool::Rectangle:
    case Tool::Ellipse:
    case Tool::Text:
    case Tool::Marquee:
    case Tool::EllipseMarquee:
    case Tool::Lasso:
    case Tool::Crop:
    case Tool::Move:
    case Tool::Hand:
    case Tool::Zoom:
        return std::nullopt;
    }
    domain::Rgba color = m_foreground;
    // o alfa da caneta é a força do traço inteiro
    color.a = static_cast<std::uint8_t>(std::lround(m_opacity * 255));
    return domain::Pen {.kind = kind, .color = color, .width = m_size, .hardness = m_hardness};
}

} // namespace click::application
