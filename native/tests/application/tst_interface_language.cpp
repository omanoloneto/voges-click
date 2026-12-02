#include "application/interface_language.h"

#include <QTest>

#include <string_view>
#include <vector>

using namespace click::application;
using namespace std::literals;

class InterfaceLanguageTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void codeAndLocaleRoundTrip()
    {
        for (const InterfaceLanguage language : interfaceLanguages) {
            QCOMPARE(languageFromLocale(languageCode(language)), std::optional {language});
        }
    }

    void localeWithRegionGivesItsLanguage()
    {
        QCOMPARE(languageFromLocale("pt-BR"), std::optional {InterfaceLanguage::Portuguese});
        QCOMPARE(languageFromLocale("es_AR"), std::optional {InterfaceLanguage::Spanish});
        QCOMPARE(languageFromLocale("en-US"), std::optional {InterfaceLanguage::English});
    }

    void languageTheInterfaceLacksGivesNothing()
    {
        QCOMPARE(languageFromLocale("fr-FR"), std::nullopt);
        QCOMPARE(languageFromLocale(""), std::nullopt);
        QCOMPARE(languageFromLocale("ptx"), std::nullopt);
    }

    void chosenLanguageWinsOverTheSystem()
    {
        const std::vector systemLocales {"es-ES"sv};
        QCOMPARE(resolveLanguage(InterfaceLanguage::Portuguese, systemLocales),
            InterfaceLanguage::Portuguese);
    }

    void withoutChoiceTheFirstKnownSystemLanguageIsUsed()
    {
        const std::vector systemLocales {"fr-FR"sv, "es-MX"sv, "pt-BR"sv};
        QCOMPARE(resolveLanguage(std::nullopt, systemLocales), InterfaceLanguage::Spanish);
    }

    void withoutChoiceAndUnknownSystemLanguageEnglishIsUsed()
    {
        const std::vector systemLocales {"fr-FR"sv, "de-DE"sv};
        QCOMPARE(resolveLanguage(std::nullopt, systemLocales), InterfaceLanguage::English);
        QCOMPARE(resolveLanguage(std::nullopt, {}), InterfaceLanguage::English);
    }
};

QTEST_APPLESS_MAIN(InterfaceLanguageTest)
#include "tst_interface_language.moc"
