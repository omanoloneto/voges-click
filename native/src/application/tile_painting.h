#pragma once

#include "application/workers.h"
#include "domain/layer.h"
#include "domain/pixel_rect.h"
#include "domain/rgba_image.h"
#include "domain/selection.h"

#include <functional>

namespace click::application {

// Pinta sobre pixels, que guardam a parte da figura que começa em (left, top), só dentro de area
// (em pixels da figura). Chamado de várias threads ao mesmo tempo, cada uma com o seu pedaço.
using Painter = std::function<void(
    domain::RgbaImage &pixels, int left, int top, const domain::PixelRect &area)>;

// live com area (em pixels da figura) pintada de novo sobre os pixels de before, tile a tile, pelas
// workers: assim um movimento não pinta por cima do anterior. before e live ocupam o mesmo lugar.
// Com uma seleção, a tinta só fica dentro dela.
void repaint(const domain::Layer &before, domain::Layer &live, const domain::PixelRect &area,
    Workers &workers, const Painter &paint, const domain::Selection *inside = nullptr);

} // namespace click::application
