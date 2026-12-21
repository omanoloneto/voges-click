#pragma once

#include "application/tool_settings.h"

#include <QColor>
#include <QIcon>

#include <cstdint>

namespace click::ui {

// O desenho de cada ferramenta, em traços simples na cor ink, nítido em telas de alta densidade.
[[nodiscard]] QIcon toolIcon(application::Tool tool, const QColor &ink);

enum class Symbol : std::uint8_t {
    Close,
    Swap,
    Undo,
    Redo,
    Plus,
    Minus,
    Fit,
    Duplicate,
    Up,
    Down,
    Merge,
    Delete,
    Size
};

[[nodiscard]] QIcon editorIcon(Symbol symbol);

} // namespace click::ui
