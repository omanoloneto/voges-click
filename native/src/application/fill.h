#pragma once

#include "domain/color.h"
#include "domain/document.h"
#include "domain/layer.h"
#include "domain/selection.h"

#include <optional>

namespace click::application {

// O balde: a camada ativa com a área ligada a (x, y), de cores a até tolerance da clicada, pintada
// com color e a força de opacity. Olha só os pixels da camada, como o 1.x. Vazia quando não há o
// que pintar: fora da figura ou numa camada escondida. Com uma seleção, só pinta dentro dela, e um
// clique fora não faz nada. Não muda nada: pode rodar em outra thread.
[[nodiscard]] std::optional<domain::Layer> filledLayer(const domain::Document &picture,
    const domain::Layer &layer, int x, int y, domain::Rgba color, double opacity, int tolerance,
    const domain::Selection *inside = nullptr);

} // namespace click::application
