#pragma once

#include "domain/rgba_image.h"

#include <QImage>

namespace click::infrastructure {

// Os pixels de image em RGBA de alfa reto, a forma de guardar do domínio.
[[nodiscard]] domain::RgbaImage rgbaOf(const QImage &image);

} // namespace click::infrastructure
