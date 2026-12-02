#pragma once

#include "application/language_store.h"

#include <QSettings>

namespace click::infrastructure {

class SettingsLanguageStore final : public application::LanguageStore {
public:
    // O QSettings é de quem chama e precisa viver mais que este objeto.
    explicit SettingsLanguageStore(QSettings &settings);

    [[nodiscard]] std::optional<application::InterfaceLanguage> chosenLanguage() const override;
    void setChosenLanguage(std::optional<application::InterfaceLanguage> language) override;

private:
    QSettings &m_settings;
};

} // namespace click::infrastructure
