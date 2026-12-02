#pragma once

#include "application/interface_language.h"
#include "application/language_store.h"

#include <optional>
#include <string>
#include <vector>

namespace click::application {

// O idioma da interface: o escolhido no menu Arquivo ou, sem escolha, o do sistema.
class LanguageChoice {
public:
    // systemLocales na ordem de preferência do sistema ("pt-BR", "en-US"...).
    LanguageChoice(LanguageStore &store, std::vector<std::string> systemLocales);

    [[nodiscard]] std::optional<InterfaceLanguage> chosen() const;
    [[nodiscard]] InterfaceLanguage current() const;

    // Vazio volta a seguir o sistema.
    void choose(std::optional<InterfaceLanguage> language);

private:
    LanguageStore &m_store;
    std::vector<std::string> m_systemLocales;
};

} // namespace click::application
