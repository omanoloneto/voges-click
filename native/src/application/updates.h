#pragma once

#include "application/interface_language.h"

#include <array>
#include <functional>
#include <optional>
#include <string_view>

namespace click::application {

using Release = std::array<int, 3>;

// Somente versões publicadas, com três números de até quatro algarismos.
[[nodiscard]] std::optional<Release> releaseNumber(std::string_view version) noexcept;

class Updates {
public:
    virtual ~Updates() = default;
    // Os callbacks voltam na thread da janela. Sem versão significa falha na consulta.
    virtual void check(std::function<void(std::optional<Release>)> done) = 0;
    [[nodiscard]] virtual bool installed() const = 0;
    virtual void launch(InterfaceLanguage language, std::function<void(bool)> done) = 0;
    [[nodiscard]] virtual bool openDownloadPage() const = 0;
};

} // namespace click::application
