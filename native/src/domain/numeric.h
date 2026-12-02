#pragma once

#include <cassert>
#include <cstddef>
#include <limits>

namespace click::domain {

// Coordenadas e lados são int (como no Qt); índices de vetor são size_t.
// Toda conversão entre os dois passa por aqui.
[[nodiscard]] constexpr std::size_t toSize(int value) noexcept
{
    assert(value >= 0);
    return static_cast<std::size_t>(value);
}

[[nodiscard]] constexpr int toInt(std::size_t value) noexcept
{
    assert(value <= static_cast<std::size_t>(std::numeric_limits<int>::max()));
    return static_cast<int>(value);
}

} // namespace click::domain
