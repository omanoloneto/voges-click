#include "application/language_choice.h"

#include <string_view>
#include <utility>

namespace click::application {

LanguageChoice::LanguageChoice(LanguageStore &store, std::vector<std::string> systemLocales)
    : m_store(store)
    , m_systemLocales(std::move(systemLocales))
{
}

std::optional<InterfaceLanguage> LanguageChoice::chosen() const
{
    return m_store.chosenLanguage();
}

InterfaceLanguage LanguageChoice::current() const
{
    const std::vector<std::string_view> locales(m_systemLocales.begin(), m_systemLocales.end());
    return resolveLanguage(chosen(), locales);
}

void LanguageChoice::choose(std::optional<InterfaceLanguage> language)
{
    m_store.setChosenLanguage(language);
}

} // namespace click::application
