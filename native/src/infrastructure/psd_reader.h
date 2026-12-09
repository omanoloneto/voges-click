#pragma once

#include "application/picture_file.h"

#include <cstdint>
#include <expected>
#include <span>

namespace click::infrastructure {

// Lê as camadas de um PSD de 8 ou 16 bits, RGB ou tons de cinza. Os bytes vêm
// de fora: cada tamanho é conferido antes de ser usado, e a memória que o
// arquivo pode pedir para os pixels passa por memoryLimit antes de ser
// alocada. Unsupported para o que ainda não lemos (CMYK, Lab, 32 bits, PSB).
[[nodiscard]] std::expected<application::ReadPicture, application::ReadFailure> readPsd(
    std::span<const std::uint8_t> bytes, std::uint64_t memoryLimit = application::readMemoryLimit);

} // namespace click::infrastructure
