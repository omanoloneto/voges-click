#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace click::application {

enum class InterfaceLanguage : std::uint8_t {
    English,
    Portuguese,
    Spanish,
};

// Na ordem em que aparecem no menu Arquivo.
constexpr std::array interfaceLanguages {
    InterfaceLanguage::English,
    InterfaceLanguage::Portuguese,
    InterfaceLanguage::Spanish,
};

// Código de duas letras, o mesmo que a 1.x grava nas preferências.
[[nodiscard]] std::string_view languageCode(InterfaceLanguage language) noexcept;

// Aceita "pt", "pt-BR" e "pt_BR"; vazio para idioma que a interface não tem.
[[nodiscard]] std::optional<InterfaceLanguage> languageFromLocale(std::string_view locale);

// O idioma escolhido ou, sem escolha, o primeiro do sistema que a interface tem; inglês se nenhum.
[[nodiscard]] InterfaceLanguage resolveLanguage(
    std::optional<InterfaceLanguage> chosen, std::span<const std::string_view> systemLocales);

} // namespace click::application
