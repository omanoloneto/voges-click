#include "application/fake_language_store.h"
#include "application/fake_picture_reader.h"
#include "application/language_choice.h"
#include "ui/canvas_view.h"
#include "ui/interface_translator.h"
#include "ui/main_window.h"
#include "ui/picture_editor.h"

#include <QAction>
#include <QMenu>
#include <QSignalSpy>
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
        const FakePictureReader reader;
        SequentialWorkers workers;
        const MainWindow window(languages, translator, reader, workers);

        QCOMPARE(menu(window, u"fileMenu"_s)->title(), u"&Arquivo"_s);
        QVERIFY(action(window, u"systemLanguageAction"_s)->isChecked());
    }

    void opensInEnglishWhenTheSystemLanguageIsNotOffered()
    {
        FakeLanguageStore store;
        LanguageChoice languages(store, {"fr-FR"});
        InterfaceTranslator translator;
        const FakePictureReader reader;
        SequentialWorkers workers;
        const MainWindow window(languages, translator, reader, workers);

        QCOMPARE(menu(window, u"fileMenu"_s)->title(), u"&File"_s);
        QCOMPARE(action(window, u"quitAction"_s)->text(), u"&Quit"_s);
    }

    void choosingALanguageInTheMenuStoresItAndTranslatesTheWindow()
    {
        FakeLanguageStore store;
        LanguageChoice languages(store, {"en-US"});
        InterfaceTranslator translator;
        const FakePictureReader reader;
        SequentialWorkers workers;
        const MainWindow window(languages, translator, reader, workers);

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
        const FakePictureReader reader;
        SequentialWorkers workers;
        const MainWindow window(languages, translator, reader, workers);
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
        const FakePictureReader reader;
        SequentialWorkers workers;
        const MainWindow window(languages, translator, reader, workers);

        QCOMPARE(action(window, u"languageAction_en"_s)->text(), u"English"_s);
        QCOMPARE(action(window, u"languageAction_pt"_s)->text(), u"Português"_s);
        QCOMPARE(action(window, u"languageAction_es"_s)->text(), u"Español"_s);
    }

    void quitUsesTheShortcutOfTheSystem()
    {
        FakeLanguageStore store;
        LanguageChoice languages(store, {"en-US"});
        InterfaceTranslator translator;
        const FakePictureReader reader;
        SequentialWorkers workers;
        const MainWindow window(languages, translator, reader, workers);

        QCOMPARE(action(window, u"quitAction"_s)->shortcut(), QKeySequence(QKeySequence::Quit));
    }

    void aBlankSheetIsReadyToPaintWhenTheAppOpens()
    {
        FakeLanguageStore store;
        LanguageChoice languages(store, {"en"});
        InterfaceTranslator translator;
        const FakePictureReader reader;
        SequentialWorkers workers;
        const MainWindow window(languages, translator, reader, workers);
        QCOMPARE(window.editor().picture().width(), 1920);
        QCOMPARE(window.editor().picture().layers().front().name, std::string("Background"));
        QVERIFY(!action(window, u"undoAction"_s)->isEnabled());
    }

    void aStrokeOnTheCanvasCanBeUndone()
    {
        FakeLanguageStore store;
        LanguageChoice languages(store, {"en"});
        InterfaceTranslator translator;
        const FakePictureReader reader;
        SequentialWorkers workers;
        MainWindow window(languages, translator, reader, workers);
        window.resize(1000, 700);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        CanvasView &canvas = window.canvas();
        const QPoint middle(canvas.width() / 2, canvas.height() / 2);
        QTest::mousePress(&canvas, Qt::LeftButton, {}, middle);
        QTest::mouseMove(&canvas, middle + QPoint(40, 10));
        QTest::mouseRelease(&canvas, Qt::LeftButton, {}, middle + QPoint(40, 10));
        QVERIFY(action(window, u"undoAction"_s)->isEnabled());
        action(window, u"undoAction"_s)->trigger();
        QVERIFY(!action(window, u"undoAction"_s)->isEnabled());
        QVERIFY(action(window, u"redoAction"_s)->isEnabled());
    }

    void anOpenedFileTakesThePlaceOfThePicture()
    {
        FakeLanguageStore store;
        LanguageChoice languages(store, {"en"});
        InterfaceTranslator translator;
        FakePictureReader reader;
        reader.answer =
            ReadPicture {.document = click::domain::Document(30, 20,
                             {{.id = 1,
                                 .name = "Photo",
                                 .pixels = click::domain::TiledImage::transparent(30, 20)}}),
                .loss = ReadLoss::None};
        SequentialWorkers workers;
        MainWindow window(languages, translator, reader, workers);
        QSignalSpy opened(&window, &MainWindow::fileOpened);
        window.openFile(u"/pictures/photo.png"_s);
        QVERIFY(opened.wait());
        QCOMPARE(opened.front().front().toBool(), true);
        QCOMPARE(window.editor().picture().width(), 30);
        QCOMPARE(reader.asked, std::optional<std::filesystem::path>(u"/pictures/photo.png"));
        QCOMPARE(window.windowTitle(), u"photo.png — Voges Click"_s);
    }

    void toolKeysChangeThePen()
    {
        FakeLanguageStore store;
        LanguageChoice languages(store, {"en"});
        InterfaceTranslator translator;
        const FakePictureReader reader;
        SequentialWorkers workers;
        const MainWindow window(languages, translator, reader, workers);
        action(window, u"eraserAction"_s)->trigger();
        QCOMPARE(window.editor().pen().kind, click::domain::PenKind::Eraser);
        action(window, u"largerAction"_s)->trigger();
        QCOMPARE(window.editor().pen().width, 13.0);
        action(window, u"softerAction"_s)->trigger();
        QCOMPARE(window.editor().pen().hardness, 0.5);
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
