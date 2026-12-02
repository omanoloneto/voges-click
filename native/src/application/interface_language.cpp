#include "application/interface_language.h"

namespace click::application {

std::string_view languageCode(InterfaceLanguage language) noexcept
{
    switch (language) {
    case InterfaceLanguage::English:
        return "en";
    case InterfaceLanguage::Portuguese:
        return "pt";
    case InterfaceLanguage::Spanish:
        return "es";
    }
    return "en";
}

std::optional<InterfaceLanguage> languageFromLocale(std::string_view locale)
{
    const std::string_view code = locale.substr(0, locale.find_first_of("-_"));
    for (const InterfaceLanguage language : interfaceLanguages) {
        if (languageCode(language) == code) {
            return language;
        }
    }
    return std::nullopt;
}

InterfaceLanguage resolveLanguage(
    std::optional<InterfaceLanguage> chosen, std::span<const std::string_view> systemLocales)
{
    if (chosen.has_value()) {
        return *chosen;
    }
    for (const std::string_view locale : systemLocales) {
        if (const auto language = languageFromLocale(locale)) {
            return *language;
        }
    }
    return InterfaceLanguage::English;
}

} // namespace click::application
