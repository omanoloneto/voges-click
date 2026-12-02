#pragma once

#include <cstdint>

namespace click::domain {

// Cor com alfa reto (não pré-multiplicado), 8 bits por canal.
struct Rgba {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 0;

    friend bool operator==(const Rgba &, const Rgba &) = default;
};

} // namespace click::domain
