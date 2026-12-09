#pragma once

#include "domain/blend_mode.h"

#include <string_view>

namespace click::infrastructure {

// A chave de quatro letras que o PSD usa para o modo.
[[nodiscard]] std::string_view psdBlendKey(domain::BlendMode mode) noexcept;

// Modos que o app não tem abrem como normal.
[[nodiscard]] domain::BlendMode blendModeOfPsdKey(std::string_view key) noexcept;

} // namespace click::infrastructure
