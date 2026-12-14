#pragma once

#include "application/picture_history.h"
#include "application/workers.h"
#include "domain/color.h"
#include "domain/selection.h"

namespace click::application {

// A seleção, ou a camada inteira sem ela, coberta por color, como o Alt+Delete do 1.x. Só numa
// camada visível; devolve se pintou.
bool fillSelected(
    PictureHistory &history, Workers &workers, domain::Rgba color, const domain::Selection *inside);

// O que está dentro da seleção sai da camada ativa, como o Delete do 1.x.
bool clearSelected(PictureHistory &history, Workers &workers, const domain::Selection &inside);

} // namespace click::application
