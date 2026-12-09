#pragma once

#include "domain/document.h"

#include <cstdint>
#include <vector>

namespace click::infrastructure {

// Um PSD de 8 bits em RGB com as camadas da figura e a figura pronta, que
// mostram os programas que não leem camadas. Os bytes são os mesmos que o
// Voges Click 1.x escreve para a mesma figura.
[[nodiscard]] std::vector<std::uint8_t> writePsd(const domain::Document &document);

} // namespace click::infrastructure
