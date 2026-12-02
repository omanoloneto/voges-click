#pragma once

#include "application/interface_language.h"

#include <optional>

namespace click::application {

// Onde fica guardado o idioma escolhido no menu Arquivo; vazio segue o sistema.
class LanguageStore {
public:
    virtual ~LanguageStore() = default;

    [[nodiscard]] virtual std::optional<InterfaceLanguage> chosenLanguage() const = 0;
    virtual void setChosenLanguage(std::optional<InterfaceLanguage> language) = 0;
};

} // namespace click::application
