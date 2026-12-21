#include "infrastructure/settings_language_store.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QString>

using namespace Qt::StringLiterals;

namespace click::infrastructure {

namespace {
const auto migrated = u"migratedLanguageFromFlutter"_s;
const auto oldKey = u"flutter.app_language"_s;
const auto languageKey = u"app_language"_s;
} // namespace

SettingsLanguageStore::SettingsLanguageStore(QSettings &settings)
    : m_settings(settings)
{
}

void SettingsLanguageStore::migrate()
{
#ifdef Q_OS_MACOS
    migrateFrom({});
#elifdef Q_OS_WIN
    migrateFrom(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + u"/shared_preferences.json"_s);
#else
    const auto data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    const auto path = data + u"/com.omanoloneto.voges_click/shared_preferences.json"_s;
    // O path_provider recorre ao nome do executável quando o GTK não informa o ID.
    migrateFrom(QFileInfo::exists(path) ? path : data + u"/voges_click/shared_preferences.json"_s);
#endif
}

void SettingsLanguageStore::migrateFrom(const QString &preferencesFile)
{
    if (m_settings.value(migrated).toBool()) {
        return;
    }
    if (!m_settings.contains(languageKey)) {
        QString code;
        if (preferencesFile.isEmpty()) {
            code = m_settings.value(oldKey).toString();
        } else {
            QFile file(preferencesFile);
            constexpr qint64 limit = 65536;
            if (QFileInfo(file).isFile() && file.open(QIODevice::ReadOnly)) {
                const auto bytes = file.read(limit + 1);
                if (bytes.size() <= limit) {
                    code = QJsonDocument::fromJson(bytes).object().value(oldKey).toString();
                }
            }
        }
        if (code.size() == 2 && application::languageFromLocale(code.toStdString())) {
            m_settings.setValue(languageKey, code);
        }
    }
    // Ao voltar para o idioma do sistema, o valor legado não deve voltar no próximo início.
    m_settings.setValue(migrated, true);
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
