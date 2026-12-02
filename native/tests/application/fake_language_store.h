#pragma once

#include "application/language_store.h"

class FakeLanguageStore final : public click::application::LanguageStore {
public:
    [[nodiscard]] std::optional<click::application::InterfaceLanguage>
    chosenLanguage() const override
    {
        return language;
    }

    void setChosenLanguage(std::optional<click::application::InterfaceLanguage> chosen) override
    {
        language = chosen;
    }

    std::optional<click::application::InterfaceLanguage> language;
};
