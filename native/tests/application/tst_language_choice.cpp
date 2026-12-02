#include "application/fake_language_store.h"
#include "application/language_choice.h"

#include <QTest>

using namespace click::application;

class LanguageChoiceTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void followsTheSystemUntilSomethingIsChosen()
    {
        FakeLanguageStore store;
        const LanguageChoice languages(store, {"pt-BR", "en-US"});

        QCOMPARE(languages.chosen(), std::nullopt);
        QCOMPARE(languages.current(), InterfaceLanguage::Portuguese);
    }

    void choosingALanguageStoresItAndUsesIt()
    {
        FakeLanguageStore store;
        LanguageChoice languages(store, {"pt-BR"});

        languages.choose(InterfaceLanguage::Spanish);

        QCOMPARE(store.language, std::optional {InterfaceLanguage::Spanish});
        QCOMPARE(languages.current(), InterfaceLanguage::Spanish);
    }

    void choosingNothingGoesBackToTheSystem()
    {
        FakeLanguageStore store;
        store.language = InterfaceLanguage::Spanish;
        LanguageChoice languages(store, {"pt-BR"});

        languages.choose(std::nullopt);

        QCOMPARE(store.language, std::nullopt);
        QCOMPARE(languages.current(), InterfaceLanguage::Portuguese);
    }
};

QTEST_APPLESS_MAIN(LanguageChoiceTest)
#include "tst_language_choice.moc"
