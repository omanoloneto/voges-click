#include "infrastructure/psd_format.h"

#include <algorithm>
#include <array>
#include <utility>

namespace click::infrastructure {

namespace {

// Na ordem de BlendMode.
constexpr std::array<std::string_view, domain::blendModes.size()> keys {
    "norm",
    "dark",
    "mul ",
    "idiv",
    "lite",
    "scrn",
    "div ",
    "lddg",
    "over",
    "sLit",
    "hLit",
    "diff",
    "smud",
    "hue ",
    "sat ",
    "colr",
    "lum ",
};

} // namespace

std::string_view psdBlendKey(domain::BlendMode mode) noexcept
{
    // a tabela tem uma linha por valor do enum
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-constant-array-index)
    return keys[std::to_underlying(mode)];
}

domain::BlendMode blendModeOfPsdKey(std::string_view key) noexcept
{
    // no MSVC o iterador de std::array não é ponteiro
    // NOLINTNEXTLINE(readability-qualified-auto)
    const auto found = std::ranges::find(keys, key);
    if (found == keys.end()) {
        return domain::BlendMode::Normal;
    }
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-constant-array-index): mesma tabela
    return domain::blendModes[static_cast<std::size_t>(found - keys.begin())];
}

} // namespace click::infrastructure
