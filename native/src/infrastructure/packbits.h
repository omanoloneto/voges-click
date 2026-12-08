#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace click::infrastructure {

// PackBits, a compressão das linhas do PSD: três ou mais bytes iguais viram
// dois, o resto vai como está em blocos de até 128.
[[nodiscard]] std::vector<std::uint8_t> packBits(std::span<const std::uint8_t> row);

// Desfaz o PackBits de source em target até enchê-lo. Bytes de fora: o que
// passar de target é ignorado, e o que faltar fica como estava.
void unpackBits(std::span<const std::uint8_t> source, std::span<std::uint8_t> target) noexcept;

} // namespace click::infrastructure
