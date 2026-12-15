#pragma once

#include "domain/document.h"
#include "domain/pixel_rect.h"

#include <optional>

namespace click::domain {

// A parte da figura que pode mostrar algo diferente de before para after,
// dentro da figura. Vazia quando nada que aparece mudou. Camadas são
// comparadas pelo id; pixels, pelos tiles que não são mais os mesmos.
[[nodiscard]] std::optional<PixelRect> changedArea(const Document &before, const Document &after);

} // namespace click::domain
