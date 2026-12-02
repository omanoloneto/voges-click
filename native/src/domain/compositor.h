#pragma once

#include "domain/document.h"
#include "domain/pixel_rect.h"
#include "domain/rgba_image.h"

namespace click::domain {

// O que a figura mostra dentro de area: as camadas visíveis, a de baixo
// primeiro, cada uma com sua opacidade e seu modo. Os modos misturam só com as
// camadas de baixo, nunca com o que estiver atrás da figura: onde nenhuma
// camada pinta, fica transparente. area precisa caber na figura.
[[nodiscard]] RgbaImage composite(const Document &document, const PixelRect &area);

// A figura inteira numa folha só.
[[nodiscard]] RgbaImage flattened(const Document &document);

} // namespace click::domain
