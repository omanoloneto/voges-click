#pragma once

#include "domain/pixel_rect.h"
#include "domain/rgba_image.h"

#include <optional>

namespace click::domain {

// A menor caixa com todo pixel que não é totalmente transparente; vazio quando não há o que ver.
[[nodiscard]] std::optional<PixelRect> opaqueBounds(const RgbaImage &image);

} // namespace click::domain
