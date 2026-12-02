#include "ui/interface_translator.h"

#include <QCoreApplication>
#include <QLibraryInfo>
#include <QLocale>
#include <QString>

using namespace Qt::StringLiterals;

namespace click::ui {

void InterfaceTranslator::apply(application::InterfaceLanguage language)
{
    QCoreApplication::removeTranslator(&m_translator);
    QCoreApplication::removeTranslator(&m_qtTranslator);
    // os textos do código já são o inglês
    if (language == application::InterfaceLanguage::English) {
        return;
    }
    const std::string_view languageCode = application::languageCode(language);
    const QString code =
        QString::fromUtf8(languageCode.data(), static_cast<qsizetype>(languageCode.size()));
    // por QLocale: o Qt traz "qtbase_pt_BR", não "qtbase_pt"
    if (m_qtTranslator.load(QLocale(code), u"qtbase"_s, u"_"_s,
            QLibraryInfo::path(QLibraryInfo::TranslationsPath))) {
        QCoreApplication::installTranslator(&m_qtTranslator);
    }
    if (m_translator.load(u":/i18n/voges-click_%1.qm"_s.arg(code))) {
        QCoreApplication::installTranslator(&m_translator);
    }
}

} // namespace click::ui
