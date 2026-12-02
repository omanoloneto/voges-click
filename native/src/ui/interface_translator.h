#pragma once

#include "application/interface_language.h"

#include <QTranslator>

namespace click::ui {

// Troca os textos da interface com o programa aberto. Precisa de um QCoreApplication vivo.
class InterfaceTranslator {
public:
    void apply(application::InterfaceLanguage language);

private:
    QTranslator m_translator;
    // textos do próprio Qt: botões dos diálogos e o menu do aplicativo no macOS
    QTranslator m_qtTranslator;
};

} // namespace click::ui
