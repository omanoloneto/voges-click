#include "infrastructure/settings_language_store.h"

#include <QString>

using namespace Qt::StringLiterals;

namespace click::infrastructure {

namespace {
// mesma chave da 1.x, para a escolha de idioma sobreviver à troca de versão
const auto languageKey = u"app_language"_s;
} // namespace

SettingsLanguageStore::SettingsLanguageStore(QSettings &settings)
    : m_settings(settings)
{
}

std::optional<application::InterfaceLanguage> SettingsLanguageStore::chosenLanguage() const
{
    const QByteArray code = m_settings.value(languageKey).toString().toUtf8();
    return application::languageFromLocale(
        std::string_view {code.constData(), static_cast<std::size_t>(code.size())});
}

void SettingsLanguageStore::setChosenLanguage(
    std::optional<application::InterfaceLanguage> language)
{
    if (!language.has_value()) {
        m_settings.remove(languageKey);
        return;
    }
    const std::string_view code = application::languageCode(*language);
    m_settings.setValue(
        languageKey, QString::fromUtf8(code.data(), static_cast<qsizetype>(code.size())));
}

} // namespace click::infrastructure
