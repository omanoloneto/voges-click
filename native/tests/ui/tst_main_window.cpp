#include "application/fake_language_store.h"
#include "application/language_choice.h"
#include "ui/interface_translator.h"
#include "ui/main_window.h"

#include <QAction>
#include <QMenu>
#include <QTest>

using namespace click::application;
using namespace click::ui;
using namespace Qt::StringLiterals;

class MainWindowTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void opensInTheSystemLanguageWhenNothingWasChosen()
    {
        FakeLanguageStore store;
        LanguageChoice languages(store, {"pt-BR"});
        InterfaceTranslator translator;
        const MainWindow window(languages, translator);

        QCOMPARE(menu(window, u"fileMenu"_s)->title(), u"&Arquivo"_s);
        QVERIFY(action(window, u"systemLanguageAction"_s)->isChecked());
    }

    void opensInEnglishWhenTheSystemLanguageIsNotOffered()
    {
        FakeLanguageStore store;
        LanguageChoice languages(store, {"fr-FR"});
        InterfaceTranslator translator;
        const MainWindow window(languages, translator);

        QCOMPARE(menu(window, u"fileMenu"_s)->title(), u"&File"_s);
        QCOMPARE(action(window, u"quitAction"_s)->text(), u"&Quit"_s);
    }

    void choosingALanguageInTheMenuStoresItAndTranslatesTheWindow()
    {
        FakeLanguageStore store;
        LanguageChoice languages(store, {"en-US"});
        InterfaceTranslator translator;
        const MainWindow window(languages, translator);

        action(window, u"languageAction_es"_s)->trigger();

        QCOMPARE(store.language, std::optional {InterfaceLanguage::Spanish});
        // o Qt avisa a troca de idioma por evento, na volta seguinte do laço
        QCoreApplication::processEvents();
        QCOMPARE(menu(window, u"fileMenu"_s)->title(), u"&Archivo"_s);
        QCOMPARE(menu(window, u"languageMenu"_s)->title(), u"&Idioma"_s);
        QCOMPARE(action(window, u"systemLanguageAction"_s)->text(), u"Idioma del &sistema"_s);
        QVERIFY(action(window, u"languageAction_es"_s)->isChecked());
    }

    void choosingTheSystemLanguageForgetsTheChoice()
    {
        FakeLanguageStore store;
        store.language = InterfaceLanguage::Spanish;
        LanguageChoice languages(store, {"pt-BR"});
        InterfaceTranslator translator;
        const MainWindow window(languages, translator);
        QVERIFY(action(window, u"languageAction_es"_s)->isChecked());

        action(window, u"systemLanguageAction"_s)->trigger();

        QCOMPARE(store.language, std::nullopt);
        QCoreApplication::processEvents();
        QCOMPARE(menu(window, u"fileMenu"_s)->title(), u"&Arquivo"_s);
    }

    void languageNamesAreNeverTranslated()
    {
        FakeLanguageStore store;
        LanguageChoice languages(store, {"pt-BR"});
        InterfaceTranslator translator;
        const MainWindow window(languages, translator);

        QCOMPARE(action(window, u"languageAction_en"_s)->text(), u"English"_s);
        QCOMPARE(action(window, u"languageAction_pt"_s)->text(), u"Português"_s);
        QCOMPARE(action(window, u"languageAction_es"_s)->text(), u"Español"_s);
    }

    void quitUsesTheShortcutOfTheSystem()
    {
        FakeLanguageStore store;
        LanguageChoice languages(store, {"en-US"});
        InterfaceTranslator translator;
        const MainWindow window(languages, translator);

        QCOMPARE(action(window, u"quitAction"_s)->shortcut(), QKeySequence(QKeySequence::Quit));
    }

private:
    static QMenu *menu(const MainWindow &window, const QString &name)
    {
        return window.findChild<QMenu *>(name);
    }

    static QAction *action(const MainWindow &window, const QString &name)
    {
        return window.findChild<QAction *>(name);
    }
};

QTEST_MAIN(MainWindowTest)
#include "tst_main_window.moc"
