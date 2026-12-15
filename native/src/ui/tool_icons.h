#pragma once

#include "application/tool_settings.h"

#include <QColor>
#include <QIcon>

namespace click::ui {

// O desenho de cada ferramenta, em traços simples na cor ink, nítido em telas de alta densidade.
[[nodiscard]] QIcon toolIcon(application::Tool tool, const QColor &ink);

} // namespace click::ui
