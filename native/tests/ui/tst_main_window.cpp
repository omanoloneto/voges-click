#include "application/fake_image_clipboard.h"
#include "application/fake_language_store.h"
#include "application/fake_picture_reader.h"
#include "application/fake_picture_writer.h"
#include "application/fake_text_renderer.h"
#include "application/language_choice.h"
#include "application/updates.h"
#include "ui/adjustment_dialog.h"
#include "ui/canvas_view.h"
#include "ui/fake_prompts.h"
#include "ui/interface_translator.h"
#include "ui/main_window.h"
#include "ui/picture_editor.h"
#include "ui/system_open.h"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QFileOpenEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPointingDevice>
#include <QPushButton>
#include <QSignalSpy>
#include <QSlider>
#include <QSpinBox>
#include <QStatusBar>
#include <QTabBar>
#include <QTabletEvent>
#include <QTest>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>

#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

using namespace click::application;
using namespace click::ui;
using namespace Qt::StringLiterals;

namespace {

// Tudo de que a janela precisa, com fakes no lugar dos arquivos e dos diálogos.
class FakeUpdates final : public Updates {
public:
    std::optional<Release> latest;
    bool available = true;
    bool started = true;
    int launches = 0;
    mutable int downloads = 0;
    void check(std::function<void(std::optional<Release>)> done) override { done(latest); }
    [[nodiscard]] bool installed() const override { return available; }
    void launch(InterfaceLanguage /*language*/, std::function<void(bool)> done) override
    {
        ++launches;
        done(started);
    }
    [[nodiscard]] bool openDownloadPage() const override
    {
        ++downloads;
        return true;
    }
};

struct World {
    explicit World(std::vector<std::string> locales = {"en"})
        : languages(store, std::move(locales))
    {
    }

    [[nodiscard]] MainWindow::Services services()
    {
        return {.languages = languages,
            .translator = translator,
            .reader = reader,
            .writer = writer,
            .text = text,
            .clipboard = clipboard,
            .workers = workers,
            .prompts = prompts};
    }

    FakeLanguageStore store;
    LanguageChoice languages;
    InterfaceTranslator translator;
    FakePictureReader reader;
    FakePictureWriter writer;
    FakeTextRenderer text;
    FakeImageClipboard clipboard;
    SequentialWorkers workers;
    FakePrompts prompts;
};

using click::domain::Rgba;
constexpr Rgba black {.r = 0, .g = 0, .b = 0, .a = 255};
constexpr Rgba white {.r = 255, .g = 255, .b = 255, .a = 255};

click::domain::Document flatPicture()
{
    return {30, 20,
        {{.id = 1, .name = "Photo", .pixels = click::domain::TiledImage::transparent(30, 20)}}};
}

} // namespace

class MainWindowTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void opensInTheSystemLanguageWhenNothingWasChosen()
    {
        World world({"pt-BR"});
        const MainWindow window(world.services());

        QCOMPARE(menu(window, u"fileMenu"_s)->title(), u"&Arquivo"_s);
        QVERIFY(action(window, u"systemLanguageAction"_s)->isChecked());
    }

    void opensInEnglishWhenTheSystemLanguageIsNotOffered()
    {
        World world({"fr-FR"});
        const MainWindow window(world.services());

        QCOMPARE(menu(window, u"fileMenu"_s)->title(), u"&File"_s);
        QCOMPARE(action(window, u"quitAction"_s)->text(), u"&Quit"_s);
    }

    void choosingALanguageInTheMenuStoresItAndTranslatesTheWindow()
    {
        World world({"en-US"});
        const MainWindow window(world.services());

        action(window, u"languageAction_es"_s)->trigger();

        QCOMPARE(world.store.language, std::optional {InterfaceLanguage::Spanish});
        // o Qt avisa a troca de idioma por evento, na volta seguinte do laço
        QCoreApplication::processEvents();
        QCOMPARE(menu(window, u"fileMenu"_s)->title(), u"&Archivo"_s);
        QCOMPARE(menu(window, u"languageMenu"_s)->title(), u"&Idioma"_s);
        QCOMPARE(action(window, u"systemLanguageAction"_s)->text(), u"Idioma del &sistema"_s);
        QVERIFY(action(window, u"languageAction_es"_s)->isChecked());
    }

    void choosingTheSystemLanguageForgetsTheChoice()
    {
        World world({"pt-BR"});
        world.store.language = InterfaceLanguage::Spanish;
        const MainWindow window(world.services());
        QVERIFY(action(window, u"languageAction_es"_s)->isChecked());

        action(window, u"systemLanguageAction"_s)->trigger();

        QCOMPARE(world.store.language, std::nullopt);
        QCoreApplication::processEvents();
        QCOMPARE(menu(window, u"fileMenu"_s)->title(), u"&Arquivo"_s);
    }

    void languageNamesAreNeverTranslated()
    {
        World world({"pt-BR"});
        const MainWindow window(world.services());

        QCOMPARE(action(window, u"languageAction_en"_s)->text(), u"English"_s);
        QCOMPARE(action(window, u"languageAction_pt"_s)->text(), u"Português"_s);
        QCOMPARE(action(window, u"languageAction_es"_s)->text(), u"Español"_s);
    }

    void quitUsesTheShortcutOfTheSystem()
    {
        World world({"en-US"});
        const MainWindow window(world.services());

        QCOMPARE(action(window, u"quitAction"_s)->shortcut(), QKeySequence(QKeySequence::Quit));
    }

    void anAdjustmentKeepsOffThePictureInTheSmallestWindow()
    {
        World world;
        MainWindow window(world.services());
        // A tela virtual da CI pode ser ainda menor que os 900 × 600 do teste da 1.2.
        window.resize(QSize(900, 600).boundedTo(window.size()));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *hue = action(window, u"hueSaturationAction"_s);
        QVERIFY(hue != nullptr);
        QCOMPARE(hue->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_U));
        hue->trigger();
        auto *dialog = window.findChild<AdjustmentDialog *>();
        QVERIFY(dialog != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(dialog));
        const auto &canvas = window.canvas();
        QVERIFY(!dialog->frameGeometry().intersects(
            QRect(canvas.mapToGlobal(QPoint()), canvas.size())));
        auto *slider = dialog->findChild<QSlider *>(u"hue"_s);
        QVERIFY(slider != nullptr);
        QCOMPARE(slider->minimum(), -180);
        QCOMPARE(slider->maximum(), 180);
        QTest::keyClick(dialog, Qt::Key_Escape);
        QVERIFY(!window.editor().canUndo());
    }

    void previewsStartFromTheOriginalAndCancelLeavesNoStep()
    {
        World world;
        MainWindow window(world.services());
        window.openPicture({2, 1,
            {{.id = 1,
                .name = "Photo",
                .pixels = click::domain::TiledImage::filled(2, 1, white)}}});
        selectBox(window, {.right = 1, .bottom = 1});
        action(window, u"brightnessContrastAction"_s)->trigger();
        auto *dialog = window.findChild<AdjustmentDialog *>();
        QVERIFY(dialog != nullptr);
        auto *slider = dialog->findChild<QSlider *>(u"brightness"_s);
        QVERIFY(slider != nullptr);
        slider->setValue(-100);
        QVERIFY(QTest::qWaitFor([dialog] { return dialog->preview().has_value(); }));
        QCOMPARE(dialog->preview()->pixels.pixel(0, 0), black);
        QCOMPARE(dialog->preview()->pixels.pixel(1, 0), white);
        slider->setValue(-50);
        QVERIFY(QTest::qWaitFor([dialog] {
            return dialog->preview().has_value() && dialog->preview()->pixels.pixel(0, 0).r == 128;
        }));
        QVERIFY(!window.editor().isDirty());
        QTest::keyClick(dialog, Qt::Key_Escape);
        QVERIFY(!window.editor().canUndo());
        QCOMPARE(window.editor().history().activeLayer().pixels.pixel(0, 0), white);
    }

    void applyingDuringPreviewCommitsOnlyTheLastValuesOnce()
    {
        World world;
        MainWindow window(world.services());
        const Rgba red {.r = 255, .a = 255};
        window.openPicture({2, 1,
            {{.id = 1, .name = "Photo", .pixels = click::domain::TiledImage::filled(2, 1, red)}}});
        action(window, u"hueSaturationAction"_s)->trigger();
        auto *dialog = window.findChild<AdjustmentDialog *>();
        QVERIFY(dialog != nullptr);
        auto *hue = dialog->findChild<QSlider *>(u"hue"_s);
        auto *saturation = dialog->findChild<QSlider *>(u"saturation"_s);
        QVERIFY(hue != nullptr && saturation != nullptr);
        hue->setValue(60);
        saturation->setValue(80);
        saturation->setValue(-40);
        QTest::mouseClick(dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Apply),
            Qt::LeftButton);
        QVERIFY(QTest::qWaitFor([&window] { return window.editor().canUndo(); }));
        const Rgba adjusted = click::domain::applyColorMatrix(
            click::domain::adjustmentMatrix({.saturation = -0.4, .hue = 60}), red);
        QCOMPARE(window.editor().history().activeLayer().pixels.pixel(0, 0), adjusted);
        window.editor().undo();
        QVERIFY(!window.editor().canUndo());
        QCOMPARE(window.editor().history().activeLayer().pixels.pixel(0, 0), red);
        window.editor().redo();
        QCOMPARE(window.editor().history().activeLayer().pixels.pixel(0, 0), adjusted);
    }

    void invertAndGrayscaleUseTheShortcutsAndRespectTheSelection()
    {
        World world;
        MainWindow window(world.services());
        const Rgba red {.r = 255, .a = 255};
        window.openPicture({2, 1,
            {{.id = 1, .name = "Photo", .pixels = click::domain::TiledImage::filled(2, 1, red)}}});
        selectBox(window, {.right = 1, .bottom = 1});
        auto *invert = action(window, u"invertColorsAction"_s);
        auto *gray = action(window, u"grayscaleAction"_s);
        QCOMPARE(invert->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_I));
        QCOMPARE(gray->shortcut(), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_U));
        invert->trigger();
        QVERIFY(QTest::qWaitFor([&window] { return window.editor().canUndo(); }));
        QCOMPARE(window.editor().history().activeLayer().pixels.pixel(0, 0),
            (Rgba {.g = 255, .b = 255, .a = 255}));
        QCOMPARE(window.editor().history().activeLayer().pixels.pixel(1, 0), red);
        window.editor().undo();
        gray->trigger();
        QVERIFY(QTest::qWaitFor([&window] { return window.editor().canUndo(); }));
        QCOMPARE(window.editor().history().activeLayer().pixels.pixel(0, 0),
            (Rgba {.r = 54, .g = 54, .b = 54, .a = 255}));
        QCOMPARE(window.editor().history().activeLayer().pixels.pixel(1, 0), red);
    }

    void anAdjustmentFinishingAfterATabChangeCannotAffectTheOtherPicture()
    {
        World world;
        MainWindow window(world.services());
        action(window, u"invertColorsAction"_s)->trigger();
        window.openPicture(flatPicture());
        QVERIFY(QTest::qWaitFor(
            [&window] { return window.findChild<AdjustmentDialog *>() == nullptr; }));
        QVERIFY(!window.editor().canUndo());
        QCOMPARE(window.editor().picture().width(), 30);
    }

    void aBlankSheetIsReadyToPaintWhenTheAppOpens()
    {
        World world({"en"});
        const MainWindow window(world.services());
        QCOMPARE(window.editor().picture().width(), 1920);
        QCOMPARE(window.editor().picture().layers().front().name, std::string("Background"));
        QVERIFY(!action(window, u"undoAction"_s)->isEnabled());
    }

    void theFirstSheetFitsOnceTheCanvasHasItsSize()
    {
        World world;
        MainWindow window(world.services());
        window.resize(1000, 700);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const CanvasView &canvas = window.canvas();
        QCOMPARE(canvas.zoom(), canvas.viewport().fittingZoom());
        action(window, u"actualSizeAction"_s)->trigger();
        window.resize(920, 650);
        QCOMPARE(canvas.zoom(), 1.0);
    }

    void aStrokeOnTheCanvasCanBeUndone()
    {
        World world({"en"});
        MainWindow window(world.services());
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

    void tabletPressureChangesWidthAndOpacityWithinOneUndoableStroke()
    {
        World world;
        MainWindow window(world.services());
        window.resize(1000, 700);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.openPicture(flatPicture());
        window.editor().changeTools([](ToolSettings &tools) {
            tools.setTool(Tool::Brush);
            tools.setSize(12);
            tools.setHardness(1);
        });
        CanvasView &canvas = window.canvas();
        const QPointingDevice pen(u"Pen"_s, 42, QInputDevice::DeviceType::Stylus,
            QPointingDevice::PointerType::Pen,
            QInputDevice::Capability::Position | QInputDevice::Capability::Pressure, 1, 1);
        const auto send = [&canvas, &pen](QEvent::Type type, double x, double pressure) {
            const auto point = canvas.viewport().toView({.x = x, .y = 10});
            const QPointF local(point.x, point.y);
            QTabletEvent event(type, &pen, local, canvas.mapToGlobal(local), pressure, 0, 0, 0, 0,
                0, {}, type == QEvent::TabletMove ? Qt::NoButton : Qt::LeftButton,
                type == QEvent::TabletRelease ? Qt::NoButton : Qt::LeftButton);
            event.ignore();
            QCoreApplication::sendEvent(&canvas, &event);
            QVERIFY(event.isAccepted());
        };
        send(QEvent::TabletPress, 3, 0.25);
        send(QEvent::TabletMove, 25, 0.75);
        send(QEvent::TabletRelease, 25, 0);

        const auto &pixels = window.editor().picture().layers().front().pixels;
        QCOMPARE(pixels.pixel(5, 10).a, 78);
        QCOMPARE(pixels.pixel(23, 10).a, 183);
        QCOMPARE(pixels.pixel(5, 13).a, 0);
        QVERIFY(pixels.pixel(23, 13).a > 0);
        window.editor().undo();
        QVERIFY(!window.editor().canUndo());
        QVERIFY(window.editor().picture().layers().front().pixels.tiles().empty());
    }

    void anOpenedFileTakesThePlaceOfThePicture()
    {
        World world({"en"});
        world.reader.answer =
            ReadPicture {.document = click::domain::Document(30, 20,
                             {{.id = 1,
                                 .name = "Photo",
                                 .pixels = click::domain::TiledImage::transparent(30, 20)}}),
                .loss = ReadLoss::None};
        MainWindow window(world.services());
        QSignalSpy opened(&window, &MainWindow::fileOpened);
        window.openFile(u"/pictures/photo.png"_s);
        QVERIFY(opened.wait());
        QCOMPARE(opened.front().front().toBool(), true);
        QCOMPARE(window.editor().picture().width(), 30);
        QCOMPARE(world.reader.asked, std::optional<std::filesystem::path>(u"/pictures/photo.png"));
        QCOMPARE(window.windowTitle(), u"photo.png[*] — Voges Click"_s);
    }

    void toolKeysChangeThePen()
    {
        World world({"en"});
        const MainWindow window(world.services());
        action(window, u"eraserAction"_s)->trigger();
        QCOMPARE(window.editor().tools().tool(), Tool::Eraser);
        action(window, u"largerAction"_s)->trigger();
        QCOMPARE(window.editor().tools().size(), 14.0);
        action(window, u"softerAction"_s)->trigger();
        QCOMPARE(window.editor().tools().hardness(), 0.55);
    }

    void saveWritesAFileOpenedWholeOverItself()
    {
        World world;
        world.reader.answer = ReadPicture {.document = flatPicture(), .loss = ReadLoss::None};
        MainWindow window(world.services());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QSignalSpy opened(&window, &MainWindow::fileOpened);
        window.openFile(u"/pictures/photo.png"_s);
        QVERIFY(opened.wait());

        QSignalSpy saved(&window, &MainWindow::fileSaved);
        QTest::keyClick(&window.canvas(), Qt::Key_S, Qt::ControlModifier);
        QVERIFY(QTest::qWaitFor([&saved] { return saved.size() == 1; }));

        QVERIFY(world.prompts.suggestedNames.isEmpty());
        QCOMPARE(
            world.writer.writtenPath, std::optional<std::filesystem::path>(u"/pictures/photo.png"));
        QCOMPARE(world.writer.writtenFormat, std::optional {SaveFormat::Png});
        QTest::keyClick(&window.canvas(), Qt::Key_S, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(world.prompts.suggestedNames, QStringList {u"photo.png"_s});
    }

    void aNewPictureAsksWhereToGoAndThenTakesTheNameOfTheFile()
    {
        World world;
        world.prompts.fileAnswer =
            ChosenFile {.path = u"/pictures/drawing"_s, .format = SaveFormat::Psd};
        MainWindow window(world.services());
        QCOMPARE(window.windowTitle(), u"Untitled[*] — Voges Click"_s);

        QSignalSpy saved(&window, &MainWindow::fileSaved);
        action(window, u"saveAction"_s)->trigger();
        QVERIFY(saved.wait());

        QCOMPARE(world.prompts.suggestedNames, QStringList {u"Untitled.psd"_s});
        QCOMPARE(world.writer.writtenPath,
            std::optional<std::filesystem::path>(u"/pictures/drawing.psd"));
        QCOMPARE(window.windowTitle(), u"drawing.psd[*] — Voges Click"_s);

        action(window, u"saveAction"_s)->trigger();
        QVERIFY(saved.wait());
        QCOMPARE(world.prompts.suggestedNames.size(), 1);
        QCOMPARE(world.writer.writes, 2);
    }

    void aChangeMarksThePictureUnsavedUntilItIsSaved()
    {
        World world;
        world.prompts.fileAnswer =
            ChosenFile {.path = u"/pictures/drawing.psd"_s, .format = SaveFormat::Psd};
        MainWindow window(world.services());
        QVERIFY(!window.isWindowModified());

        window.editor().setActiveLayerOpacity(0.5);
        QVERIFY(window.isWindowModified());

        QSignalSpy saved(&window, &MainWindow::fileSaved);
        action(window, u"saveAction"_s)->trigger();
        QVERIFY(saved.wait());
        QVERIFY(!window.isWindowModified());
    }

    void aLayeredPictureSavedAsAFlatFormatIsOnlyACopy()
    {
        World world;
        world.prompts.fileAnswer =
            ChosenFile {.path = u"/pictures/drawing.png"_s, .format = SaveFormat::Psd};
        MainWindow window(world.services());
        window.editor().setActiveLayerOpacity(0.5);

        QSignalSpy saved(&window, &MainWindow::fileSaved);
        action(window, u"saveAsAction"_s)->trigger();
        QVERIFY(saved.wait());

        QCOMPARE(world.writer.writtenFormat, std::optional {SaveFormat::Png});
        QVERIFY(window.isWindowModified());
        QCOMPARE(window.source().path, std::nullopt);
        QVERIFY(window.statusBar()->currentMessage().contains(u"PNG"_s));
    }

    void aSaveThatFailsWarnsAndKeepsTheChanges()
    {
        World world;
        world.writer.answer = std::unexpected(WriteFailure::CouldNotWrite);
        world.prompts.fileAnswer =
            ChosenFile {.path = u"/pictures/drawing.psd"_s, .format = SaveFormat::Psd};
        MainWindow window(world.services());
        window.editor().setActiveLayerOpacity(0.5);

        QSignalSpy saved(&window, &MainWindow::fileSaved);
        action(window, u"saveAction"_s)->trigger();
        QVERIFY(saved.wait());

        QCOMPARE(saved.front().front().toBool(), false);
        QCOMPARE(world.prompts.warnings.size(), 1);
        QVERIFY(window.isWindowModified());
        QCOMPARE(window.source().path, std::nullopt);
    }

    void anUpdateChecksAgainThenAsksAboutEachDirtyPicture()
    {
        QCoreApplication::setApplicationVersion(u"2.0.0"_s);
        World world;
        FakeUpdates updates;
        auto services = world.services();
        services.updates = &updates;
        MainWindow window(services);
        window.show();
        auto *button = window.findChild<QToolButton *>(u"updateStatus"_s);
        QVERIFY(button != nullptr);
        QCOMPARE(button->text(), u"Check for updates"_s);
        updates.latest = Release {2, 0, 0};
        button->click();
        QCOMPARE(button->text(), u"Up to date"_s);
        updates.latest = Release {2, 0, 1};
        button->click();
        QCOMPARE(button->text(), u"Update to 2.0.1"_s);
        window.editor().setActiveLayerOpacity(0.5);
        window.openPicture(flatPicture());
        window.editor().setActiveLayerOpacity(0.2);
        button->click();
        QCOMPARE(updates.launches, 0);
        QVERIFY(window.isVisible());
        world.prompts.unsavedAnswer = UnsavedChoice::Discard;
        world.prompts.askedToSave.clear();
        button->click();
        QCOMPARE(world.prompts.askedToSave.size(), 2);
        QCOMPARE(updates.launches, 1);
        QVERIFY(!window.isVisible());
    }

    void updatingFirstAsksAboutAnUnconfirmedTransform()
    {
        QCoreApplication::setApplicationVersion(u"2.0.0"_s);
        World world;
        FakeUpdates updates;
        updates.latest = Release {2, 1, 0};
        auto services = world.services();
        services.updates = &updates;
        MainWindow window(services);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        selectBox(window, {.left = 0, .top = 0, .right = 10, .bottom = 10});
        action(window, u"transformAction"_s)->trigger();
        QTest::keyClick(&window.canvas(), Qt::Key_Right, Qt::ShiftModifier);
        auto *button = window.findChild<QToolButton *>(u"updateStatus"_s);
        QVERIFY(button != nullptr);
        button->click();
        QCOMPARE(window.editor().transform(), nullptr);
        QCOMPARE(world.prompts.askedToSave.size(), 1);
        QVERIFY(window.isWindowModified());
        QVERIFY(window.isVisible());
        QCOMPARE(updates.launches, 0);
    }

    void exportingACopyBeforeAnUpdateKeepsTheOriginalOpen()
    {
        QCoreApplication::setApplicationVersion(u"2.0.0"_s);
        World world;
        world.prompts.unsavedAnswer = UnsavedChoice::Save;
        world.prompts.fileAnswer =
            ChosenFile {.path = u"/pictures/drawing.png"_s, .format = SaveFormat::Png};
        FakeUpdates updates;
        updates.latest = Release {2, 1, 0};
        auto services = world.services();
        services.updates = &updates;
        MainWindow window(services);
        window.show();
        window.editor().setActiveLayerOpacity(0.5);
        auto *button = window.findChild<QToolButton *>(u"updateStatus"_s);
        QVERIFY(button != nullptr);
        QSignalSpy saved(&window, &MainWindow::fileSaved);
        button->click();
        QVERIFY(saved.wait());
        QVERIFY(saved.first().first().toBool());
        QVERIFY(window.isVisible());
        QVERIFY(window.isWindowModified());
        QCOMPARE(updates.launches, 0);
    }

    void aFailedUpdaterKeepsTheEditorOpenAndOffersTheDownloadPage()
    {
        QCoreApplication::setApplicationVersion(u"2.0.0"_s);
        World world;
        FakeUpdates updates;
        updates.latest = Release {2, 1, 0};
        updates.started = false;
        auto services = world.services();
        services.updates = &updates;
        MainWindow window(services);
        window.show();
        auto *button = window.findChild<QToolButton *>(u"updateStatus"_s);
        QVERIFY(button != nullptr);
        button->click();
        QVERIFY(window.isVisible());
        QVERIFY(window.isEnabled());
        QCOMPARE(world.prompts.warnings.size(), 1);
        button->click();
        QCOMPARE(updates.downloads, 1);
        QCOMPARE(updates.launches, 1);
    }

    void closingWithChangesAsksAndCancelKeepsTheWindow()
    {
        World world;
        MainWindow window(world.services());
        window.show();
        window.editor().setActiveLayerOpacity(0.5);

        QVERIFY(!window.close());
        QCOMPARE(world.prompts.askedToSave, QStringList {u"Untitled"_s});

        world.prompts.unsavedAnswer = UnsavedChoice::Discard;
        QVERIFY(window.close());
    }

    void closingCanSaveFirst()
    {
        World world;
        world.prompts.unsavedAnswer = UnsavedChoice::Save;
        world.prompts.fileAnswer =
            ChosenFile {.path = u"/pictures/drawing.psd"_s, .format = SaveFormat::Psd};
        MainWindow window(world.services());
        window.show();
        window.editor().setActiveLayerOpacity(0.5);

        QSignalSpy saved(&window, &MainWindow::fileSaved);
        window.close();
        QVERIFY(saved.wait());
        QCOMPARE(world.writer.writes, 1);
        QVERIFY(!window.isVisible());
    }

    void aFileOpensInANewTabAndThePictureWithChangesStays()
    {
        World world;
        world.reader.answer = ReadPicture {.document = flatPicture(), .loss = ReadLoss::None};
        MainWindow window(world.services());
        window.editor().setActiveLayerOpacity(0.5);

        QSignalSpy opened(&window, &MainWindow::fileOpened);
        window.openFile(u"/pictures/photo.png"_s);
        QVERIFY(opened.wait());

        QVERIFY(world.prompts.askedToSave.isEmpty());
        QCOMPARE(window.pictures().count(), std::size_t {2});
        QCOMPARE(window.pictures().activeIndex(), std::size_t {1});
        QCOMPARE(tabNames(window), (QStringList {u"Untitled •"_s, u"photo.png"_s}));
    }

    void aFileTakesThePlaceOfTheUntouchedStartPicture()
    {
        World world;
        world.reader.answer = ReadPicture {.document = flatPicture(), .loss = ReadLoss::None};
        MainWindow window(world.services());
        QSignalSpy opened(&window, &MainWindow::fileOpened);
        window.openFile(u"/pictures/photo.png"_s);
        QVERIFY(opened.wait());
        QCOMPARE(window.pictures().count(), std::size_t {1});
        QCOMPARE(window.editor().picture().width(), 30);
    }

    void openShowsEveryChosenFileInItsOwnTab()
    {
        World world;
        world.reader.answers.emplace(u"/photos/cat.png", ReadPicture {.document = flatPicture()});
        world.reader.answers.emplace(u"/photos/dog.png",
            ReadPicture {.document = click::domain::Document(50, 40,
                             {{.id = 1,
                                 .name = "Photo",
                                 .pixels = click::domain::TiledImage::transparent(50, 40)}})});
        world.prompts.filesToOpen = {u"/photos/cat.png"_s, u"/photos/dog.png"_s};
        MainWindow window(world.services());
        QSignalSpy opened(&window, &MainWindow::fileOpened);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTest::keyClick(&window.canvas(), Qt::Key_O, Qt::ControlModifier);
        QVERIFY(QTest::qWaitFor([&opened] { return opened.size() == 2; }));
        QCOMPARE(tabNames(window), (QStringList {u"cat.png"_s, u"dog.png"_s}));
        QCOMPARE(window.pictures().at(0).history.picture().width(), 30);
        QCOMPARE(window.editor().picture().width(), 50);
        QCOMPARE(window.windowTitle(), u"dog.png[*] — Voges Click"_s);
        QVERIFY(!window.editor().isDirty());
        world.prompts.filesToOpen.clear();
        action(window, u"openAction"_s)->trigger();
        QCOMPARE(opened.size(), 2);
    }

    void aMissingFileAndADamagedFileDoNotStopTheNextOne()
    {
        World world;
        world.reader.answers.emplace(
            u"/photos/notes.png", std::unexpected(ReadFailure::NotAPicture));
        world.reader.answers.emplace(u"/photos/dog.png", ReadPicture {.document = flatPicture()});
        world.prompts.filesToOpen = {
            u"/photos/missing.png"_s, u"/photos/notes.png"_s, u"/photos/dog.png"_s};
        MainWindow window(world.services());
        QSignalSpy opened(&window, &MainWindow::fileOpened);
        action(window, u"openAction"_s)->trigger();
        QVERIFY(QTest::qWaitFor([&opened] { return opened.size() == 3; }));
        QVERIFY(!opened.at(0).front().toBool());
        QVERIFY(!opened.at(1).front().toBool());
        QVERIFY(opened.at(2).front().toBool());
        QCOMPARE(world.prompts.warnings.size(), 2);
        QCOMPARE(tabNames(window), (QStringList {u"dog.png"_s}));
    }

    void systemOpensFromLaunchAndLaterArriveInOrder()
    {
        World world;
        world.reader.answer = ReadPicture {.document = flatPicture()};
        auto &app = *QCoreApplication::instance();
        SystemOpen requests(
            app, {u"--flag"_s, u"/photos/cat.png"_s, u"/photos/dog.png"_s, u"/photos/cat.png"_s});
        QFileOpenEvent early(u"/photos/tucano azul.png"_s);
        QCoreApplication::sendEvent(&app, &early);
        MainWindow window(world.services());
        QSignalSpy opened(&window, &MainWindow::fileOpened);
        requests.deliverTo(window);
        QFileOpenEvent remote(QUrl(u"https://example.org/remote.png"_s));
        QCoreApplication::sendEvent(&app, &remote);
        QFileOpenEvent later(QUrl::fromLocalFile(u"/photos/dog.png"_s));
        QCoreApplication::sendEvent(&app, &later);
        QVERIFY(QTest::qWaitFor([&opened] { return opened.size() == 5; }));
        QCOMPARE(
            tabNames(window), (QStringList {u"cat.png"_s, u"dog.png"_s, u"tucano azul.png"_s}));
        QCOMPARE(window.pictures().activeIndex(), std::size_t {1});
    }

    void aFileArrivingDuringADialogDoesNotChangeItsTarget()
    {
        World world;
        world.reader.answer = ReadPicture {.document = flatPicture()};
        MainWindow window(world.services());
        window.openFile(u"/photos/cat.png"_s);
        QSignalSpy opened(&window, &MainWindow::fileOpened);
        QDialog dialog(&window);
        dialog.open();
        QTest::qWait(100);
        QVERIFY(opened.isEmpty());
        dialog.reject();
        QVERIFY(QTest::qWaitFor([&opened] { return opened.size() == 1; }));
        QCOMPARE(tabNames(window), (QStringList {u"cat.png"_s}));
    }

    void simultaneousRequestsOpenInOrderAndTheLastDuplicateComesToTheFront()
    {
        World world;
        world.reader.answer = ReadPicture {.document = flatPicture(), .loss = ReadLoss::None};
        MainWindow window(world.services());
        QSignalSpy opened(&window, &MainWindow::fileOpened);
        window.openFile(u"/photos/cat.png"_s);
        window.openFile(u"/photos/dog.png"_s);
        window.openFile(u"/photos/cat.png"_s);
        QVERIFY(QTest::qWaitFor([&opened] { return opened.size() == 3; }));
        QCOMPARE(tabNames(window), (QStringList {u"cat.png"_s, u"dog.png"_s}));
        QCOMPARE(window.pictures().activeIndex(), std::size_t {0});
        QCOMPARE(world.reader.asked, std::optional<std::filesystem::path>(u"/photos/dog.png"));
    }

    void aFileAlreadyOpenComesToTheFront()
    {
        World world;
        world.reader.answer = ReadPicture {.document = flatPicture(), .loss = ReadLoss::None};
        world.prompts.sizeAnswer = QSize(10, 10);
        MainWindow window(world.services());
        QSignalSpy opened(&window, &MainWindow::fileOpened);
        window.openFile(u"/pictures/photo.png"_s);
        QVERIFY(opened.wait());
        action(window, u"newAction"_s)->trigger();
        world.reader.asked.reset();

        window.openFile(u"/pictures/photo.png"_s);

        QCOMPARE(opened.size(), 2);
        QCOMPARE(world.reader.asked, std::nullopt);
        QCOMPARE(window.pictures().count(), std::size_t {2});
        QCOMPARE(window.pictures().activeIndex(), std::size_t {0});
    }

    void newAsksTheSizeAndOpensAWhitePictureInANewTab()
    {
        World world;
        world.prompts.sizeAnswer = QSize(640, 480);
        MainWindow window(world.services());
        action(window, u"newAction"_s)->trigger();

        QCOMPARE(world.prompts.askedSize, std::optional {QSize(1920, 1080)});
        QCOMPARE(window.pictures().count(), std::size_t {2});
        QCOMPARE(window.editor().picture().width(), 640);
        QCOMPARE(window.editor().picture().layers().front().pixels.pixel(0, 0),
            (click::domain::Rgba {.r = 255, .g = 255, .b = 255, .a = 255}));
    }

    void eachPictureKeepsItsHistoryAndItsZoom()
    {
        World world;
        world.prompts.sizeAnswer = QSize(100, 100);
        MainWindow window(world.services());
        window.resize(1000, 700);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        CanvasView &canvas = window.canvas();
#ifdef Q_OS_MACOS
        constexpr auto control = Qt::MetaModifier;
#else
        constexpr auto control = Qt::ControlModifier;
#endif
        window.editor().setActiveLayerOpacity(0.5);
        window.canvas().setZoom(2);

        QTest::keyClick(&canvas, Qt::Key_N, Qt::ControlModifier);
        QVERIFY(!action(window, u"undoAction"_s)->isEnabled());
        QVERIFY(window.canvas().zoom() != 2);

        QTest::keyClick(&canvas, Qt::Key_Tab, control | Qt::ShiftModifier);
        QCOMPARE(window.pictures().activeIndex(), std::size_t {0});
        QVERIFY(action(window, u"undoAction"_s)->isEnabled());
        QCOMPARE(window.canvas().zoom(), 2.0);

        QTest::keyClick(&canvas, Qt::Key_Tab, control);
        QCOMPARE(window.editor().picture().width(), 100);
        QTest::keyClick(&canvas, Qt::Key_W, Qt::ControlModifier);
        QCOMPARE(window.pictures().count(), std::size_t {1});
        QCOMPARE(canvas.zoom(), 2.0);
    }

    void choosingATabShowsItsPicture()
    {
        World world;
        world.prompts.sizeAnswer = QSize(100, 100);
        MainWindow window(world.services());
        action(window, u"newAction"_s)->trigger();
        tabs(window)->setCurrentIndex(0);
        QCOMPARE(window.editor().picture().width(), 1920);
    }

    void closingAPictureWithChangesAsksAndTheLastLeavesABlankOne()
    {
        World world;
        world.prompts.unsavedAnswer = UnsavedChoice::Discard;
        MainWindow window(world.services());
        window.editor().setActiveLayerOpacity(0.5);

        action(window, u"closeAction"_s)->trigger();

        QCOMPARE(world.prompts.askedToSave, QStringList {u"Untitled"_s});
        QCOMPARE(window.pictures().count(), std::size_t {1});
        QVERIFY(window.pictures().active().isUntouched());
        QVERIFY(!action(window, u"undoAction"_s)->isEnabled());
    }

    void closingATabCanBeCancelled()
    {
        World world;
        world.prompts.sizeAnswer = QSize(10, 10);
        MainWindow window(world.services());
        action(window, u"newAction"_s)->trigger();
        window.editor().setActiveLayerOpacity(0.5);

        Q_EMIT tabs(window)->tabCloseRequested(1);

        QCOMPARE(world.prompts.askedToSave.size(), 1);
        QCOMPARE(window.pictures().count(), std::size_t {2});
    }

    void closingTheWindowAsksAboutEachPictureWithChanges()
    {
        World world;
        world.prompts.sizeAnswer = QSize(10, 10);
        world.prompts.unsavedAnswer = UnsavedChoice::Discard;
        MainWindow window(world.services());
        window.show();
        window.editor().setActiveLayerOpacity(0.5);
        action(window, u"newAction"_s)->trigger();
        action(window, u"newAction"_s)->trigger();
        window.editor().setActiveLayerOpacity(0.5);

        QVERIFY(window.close());
        QCOMPARE(world.prompts.askedToSave, (QStringList {u"Untitled"_s, u"Untitled"_s}));
    }

    void aPsdThatDidNotOpenWholeAsksForANewFile()
    {
        World world;
        world.reader.answer = ReadPicture {.document = flatPicture(), .loss = ReadLoss::Flattened};
        MainWindow window(world.services());
        QSignalSpy opened(&window, &MainWindow::fileOpened);
        window.openFile(u"/pictures/art.psd"_s);
        QVERIFY(opened.wait());

        action(window, u"saveAction"_s)->trigger();
        QCOMPARE(world.prompts.suggestedNames, QStringList {u"art.psd"_s});
        QCOMPARE(world.writer.writes, 0);
    }

    void newLayersAreNumberedAndGoAboveTheActiveOne()
    {
        World world;
        const MainWindow window(world.services());
        action(window, u"newLayerAction"_s)->trigger();
        action(window, u"newLayerAction"_s)->trigger();

        QCOMPARE(layerNames(window), (QStringList {u"Layer 2"_s, u"Layer 1"_s, u"Background"_s}));
        QCOMPARE(window.editor().history().activeLayer().name, std::string("Layer 2"));
        QCOMPARE(list(window)->currentRow(), 0);
    }

    void theLayerMenuOnlyOffersWhatCanBeDone()
    {
        World world;
        const MainWindow window(world.services());
        QVERIFY(!action(window, u"deleteLayerAction"_s)->isEnabled());
        QVERIFY(!action(window, u"mergeDownAction"_s)->isEnabled());
        QVERIFY(!action(window, u"flattenAction"_s)->isEnabled());

        action(window, u"newLayerAction"_s)->trigger();
        QVERIFY(action(window, u"deleteLayerAction"_s)->isEnabled());
        QVERIFY(action(window, u"mergeDownAction"_s)->isEnabled());
        QVERIFY(action(window, u"flattenAction"_s)->isEnabled());
        QVERIFY(!action(window, u"raiseLayerAction"_s)->isEnabled());

        action(window, u"mergeDownAction"_s)->trigger();
        QCOMPARE(layerNames(window), QStringList {u"Background"_s});
    }

    void choosingARowMakesThatLayerActive()
    {
        World world;
        const MainWindow window(world.services());
        action(window, u"newLayerAction"_s)->trigger();
        list(window)->setCurrentRow(1);
        QCOMPARE(window.editor().history().activeLayer().name, std::string("Background"));
        QVERIFY(action(window, u"raiseLayerAction"_s)->isEnabled());
    }

    void theLayerCheckStateStillWorksFromTheKeyboard()
    {
        World world;
        MainWindow window(world.services());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTest::keyClick(list(window), Qt::Key_Space);
        QCoreApplication::processEvents();
        QVERIFY(!window.editor().picture().layers().front().visible);
        QVERIFY(action(window, u"undoAction"_s)->isEnabled());
    }

    void theEyeHidesALayerAndItsNameStillEditsInPlace()
    {
        World world;
        MainWindow window(world.services());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QListWidget *layers = list(window);
        const QRect row = layers->visualItemRect(layers->item(0));
        QTest::mouseClick(layers->viewport(), Qt::LeftButton, {}, QPoint(20, row.center().y()));
        QCoreApplication::processEvents();
        QVERIFY(!window.editor().picture().layers().front().visible);
        QVERIFY(action(window, u"undoAction"_s)->isEnabled());
        QTest::mouseClick(layers->viewport(), Qt::LeftButton, {}, row.center());
        QTest::mouseDClick(layers->viewport(), Qt::LeftButton, {}, row.center());
        auto *input = layers->findChild<QLineEdit *>();
        QVERIFY(input != nullptr);
        input->selectAll();
        QTest::keyClicks(input, u"Cloud"_s);
        QTest::keyClick(input, Qt::Key_Return);
        QVERIFY(QTest::qWaitFor(
            [&window] { return window.editor().history().activeLayer().name == "Cloud"; }));
        QVERIFY(!window.editor().history().activeLayer().visible);
    }

    void aLayerIsRenamedInTheListAndAnEmptyNameGoesBack()
    {
        World world;
        const MainWindow window(world.services());
        list(window)->item(0)->setText(u"Sky"_s);
        QCoreApplication::processEvents();
        QCOMPARE(window.editor().picture().layers().front().name, std::string("Sky"));

        list(window)->item(0)->setText(u"  "_s);
        QCoreApplication::processEvents();
        QCOMPARE(list(window)->item(0)->text(), u"Sky"_s);
    }

    void theMenuRenamesWithTheNameAsked()
    {
        World world;
        world.prompts.layerNameAnswer = u"Paper"_s;
        const MainWindow window(world.services());
        action(window, u"renameLayerAction"_s)->trigger();
        QCOMPARE(layerNames(window), QStringList {u"Paper"_s});
    }

    void draggingARowMovesTheLayer()
    {
        World world;
        const MainWindow window(world.services());
        action(window, u"newLayerAction"_s)->trigger();
        action(window, u"newLayerAction"_s)->trigger();

        // a de cima vai para o fundo
        QVERIFY(list(window)->model()->moveRow({}, 0, {}, 3));
        QCoreApplication::processEvents();
        QCOMPARE(window.editor().picture().layers().front().name, std::string("Layer 2"));
        QCOMPARE(layerNames(window), (QStringList {u"Layer 1"_s, u"Background"_s, u"Layer 2"_s}));
    }

    void opacityAndBlendModeChangeTheActiveLayer()
    {
        World world;
        const MainWindow window(world.services());
        window.findChild<QSlider *>(u"layerOpacity"_s)->setValue(40);
        QCOMPARE(window.editor().history().activeLayer().opacity, 0.4);

        auto *blend = window.findChild<QComboBox *>(u"layerBlend"_s);
        blend->setCurrentIndex(blend->findData(static_cast<int>(click::domain::BlendMode::Screen)));
        QCOMPARE(window.editor().history().activeLayer().blend, click::domain::BlendMode::Screen);
    }

    void layerKeysMoveTheLayerAndChooseAnother()
    {
        World world;
        MainWindow window(world.services());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        CanvasView &canvas = window.canvas();
        const auto &history = window.editor().history();
        constexpr auto control = Qt::ControlModifier;
        constexpr auto both = control | Qt::ShiftModifier;
        QTest::keyClick(&canvas, Qt::Key_N, both);
        QCOMPARE(layerNames(window), (QStringList {u"Layer 1"_s, u"Background"_s}));
        const int first = history.activeLayerId();
        QTest::keyClick(&canvas, Qt::Key_J, control);
        QCOMPARE(layerNames(window).size(), 3);
        const int top = history.activeLayerId();
        QTest::keyClick(&canvas, Qt::Key_BracketLeft, Qt::AltModifier);
        QCOMPARE(history.activeLayerId(), first);
        QTest::keyClick(&canvas, Qt::Key_BracketRight, Qt::AltModifier);
        QCOMPARE(history.activeLayerId(), top);
        QTest::keyClick(&canvas, Qt::Key_BracketLeft, control);
        QCOMPARE(history.picture().layers()[1].id, top);
        QTest::keyClick(&canvas, Qt::Key_BracketLeft, both);
        QCOMPARE(history.picture().layers().front().id, top);
        QTest::keyClick(&canvas, Qt::Key_BracketRight, control);
        QCOMPARE(history.picture().layers()[1].id, top);
        QTest::keyClick(&canvas, Qt::Key_BracketRight, both);
        QCOMPARE(history.picture().layers().back().id, top);
        QTest::keyClick(&canvas, Qt::Key_Comma, control);
        QVERIFY(!history.activeLayer().visible);
        QTest::keyClick(&canvas, Qt::Key_Comma, control);
        QVERIFY(history.activeLayer().visible);
        QTest::keyClick(&canvas, Qt::Key_E, control);
        QCOMPARE(layerNames(window).size(), 2);
    }

    void colorKeysSwapAndResetTheColors()
    {
        World world;
        MainWindow window(world.services());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTest::keyClick(&window.canvas(), Qt::Key_X);
        QCOMPARE(window.editor().tools().foreground(), white);
        QCOMPARE(window.editor().tools().background(), black);
        QTest::keyClick(&window.canvas(), Qt::Key_D);
        QCOMPARE(window.editor().tools().foreground(), black);
    }

    void brushKeysStepSizeAndHardnessFromTheirCurrentValues()
    {
        World world;
        MainWindow window(world.services());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        CanvasView &canvas = window.canvas();
        QTest::keyClick(&canvas, Qt::Key_BracketRight);
        QCOMPARE(window.editor().tools().size(), 14.0);
        QTest::keyClick(&canvas, Qt::Key_BracketLeft);
        QCOMPARE(window.editor().tools().size(), 12.0);
        QTest::keyClick(&canvas, Qt::Key_BraceLeft);
        QCOMPARE(window.editor().tools().hardness(), 0.55);
        QTest::keyClick(&canvas, Qt::Key_BracketRight, Qt::ShiftModifier);
        QCOMPARE(window.editor().tools().hardness(), 0.8);
    }

    void digitsSetTheOpacityOfTheLayerWhenTheToolHasNone()
    {
        World world;
        MainWindow window(world.services());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        CanvasView &canvas = window.canvas();
        QTest::keyClick(&canvas, Qt::Key_5);
        QCOMPARE(window.editor().tools().opacity(), 0.5);
        QTest::keyClick(&canvas, Qt::Key_0);
        QCOMPARE(window.editor().tools().opacity(), 1.0);
        QTest::keyClick(&canvas, Qt::Key_V);
        QCOMPARE(window.editor().tools().tool(), Tool::Move);
        QTest::keyClick(&canvas, Qt::Key_3, Qt::KeypadModifier);
        QCOMPARE(window.editor().history().activeLayer().opacity, 0.3);
        QCOMPARE(window.editor().tools().opacity(), 1.0);
        QTest::keyClick(&canvas, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(window.editor().history().activeLayer().opacity, 1.0);
    }

    void zoomKeysIncludeTheNumberPadAndAlternateActualSize()
    {
        World world;
        MainWindow window(world.services());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        CanvasView &canvas = window.canvas();
        QTest::keyClick(&canvas, Qt::Key_1, Qt::ControlModifier);
        QCOMPARE(canvas.zoom(), 1.0);
        QTest::keyClick(&canvas, Qt::Key_Plus, Qt::ControlModifier | Qt::KeypadModifier);
        QCOMPARE(canvas.zoom(), 1.5);
        QTest::keyClick(&canvas, Qt::Key_0, Qt::ControlModifier);
        QCOMPARE(canvas.zoom(), canvas.viewport().fittingZoom());
        QTest::keyClick(&canvas, Qt::Key_0, Qt::ControlModifier | Qt::AltModifier);
        QCOMPARE(canvas.zoom(), 1.0);
        QTest::keyClick(&canvas, Qt::Key_Equal, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(canvas.zoom(), 1.5);
    }

    void digitsSetTheOpacityOfThePaint()
    {
        World world;
        const MainWindow window(world.services());
        window.findChild<QAction *>(u"opacityAction3"_s)->trigger();
        QCOMPARE(window.editor().tools().opacity(), 0.3);
        QCOMPARE(window.editor().tools().pen()->color.a, std::uint8_t {77});
        QCOMPARE(window.findChild<QSpinBox *>(u"toolOpacity"_s)->value(), 30);
        window.findChild<QAction *>(u"opacityAction0"_s)->trigger();
        QCOMPARE(window.editor().tools().opacity(), 1.0);
    }

    void theOptionsFollowTheToolAndKeepThePreviousValues()
    {
        World world;
        MainWindow window(world.services());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *size = window.findChild<QSpinBox *>(u"toolSize"_s);
        auto *tolerance = window.findChild<QSpinBox *>(u"toolTolerance"_s);
        auto *opacity = window.findChild<QSpinBox *>(u"toolOpacity"_s);
        auto *filled = window.findChild<QCheckBox *>(u"toolFilled"_s);
        QVERIFY(size->isVisible());
        QVERIFY(!tolerance->isVisible());
        size->setValue(51);
        action(window, u"fillAction"_s)->trigger();
        QVERIFY(QTest::qWaitFor([tolerance] { return tolerance->isVisible(); }));
        QVERIFY(!size->isVisible());
        QVERIFY(opacity->isVisible());
        action(window, u"handAction"_s)->trigger();
        QVERIFY(QTest::qWaitFor([opacity] { return !opacity->isVisible(); }));
        QVERIFY(!tolerance->isVisible());
        action(window, u"rectangleAction"_s)->trigger();
        QVERIFY(QTest::qWaitFor([filled] { return filled->isVisible(); }));
        QTest::mouseClick(filled, Qt::LeftButton);
        QVERIFY(window.editor().tools().filled());
        action(window, u"brushAction"_s)->trigger();
        QVERIFY(QTest::qWaitFor([filled] { return !filled->isVisible(); }));
        QVERIFY(size->isVisible());
        QCOMPARE(size->value(), 51);
    }

    void theOptionsBarChangesTheTool()
    {
        World world;
        const MainWindow window(world.services());
        window.findChild<QSpinBox *>(u"toolSize"_s)->setValue(40);
        window.findChild<QSpinBox *>(u"toolHardness"_s)->setValue(25);
        QCOMPARE(window.editor().tools().size(), 40.0);
        QCOMPARE(window.editor().tools().hardness(), 0.25);
        action(window, u"pencilAction"_s)->trigger();
        QVERIFY(!window.findChild<QSpinBox *>(u"toolHardness"_s)->isEnabled());
    }

    void aSwatchIsTheForegroundAndARightClickTheBackground()
    {
        World world;
        MainWindow window(world.services());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *red = window.findChild<QToolButton *>(u"swatch3"_s);
        QTest::mouseClick(red, Qt::LeftButton);
        QCOMPARE(window.editor().tools().foreground(),
            (Rgba {.r = 0xED, .g = 0x1C, .b = 0x24, .a = 255}));
        auto *yellow = window.findChild<QToolButton *>(u"swatch5"_s);
        QTest::mouseClick(yellow, Qt::RightButton);
        QCOMPARE(window.editor().tools().background(),
            (Rgba {.r = 0xFF, .g = 0xF2, .b = 0x00, .a = 255}));
    }

    void closingAndRestoringThePaletteKeepsBothColors()
    {
        World world;
        MainWindow window(world.services());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *colors = window.findChild<QDockWidget *>(u"colorPanel"_s);
        QTest::keyClick(colors->findChild<QToolButton *>(u"swatch3"_s), Qt::Key_Space);
        QTest::mouseClick(colors->findChild<QToolButton *>(u"swapColors"_s), Qt::LeftButton);
        QTest::mouseClick(colors->findChild<QToolButton *>(u"closePanel"_s), Qt::LeftButton);
        QVERIFY(!colors->isVisible());
        colors->toggleViewAction()->trigger();
        QVERIFY(colors->isVisible());
        QCOMPARE(window.editor().tools().foreground(), white);
        QCOMPARE(window.editor().tools().background(),
            (Rgba {.r = 0xED, .g = 0x1C, .b = 0x24, .a = 255}));
        QCOMPARE(colors->findChild<QToolButton *>(u"backgroundColor"_s)->text(), u"#ED1C24"_s);
    }

    void theColorButtonsAskTheSystemPicker()
    {
        World world;
        world.prompts.colorAnswer = Rgba {.r = 1, .g = 2, .b = 3, .a = 255};
        const MainWindow window(world.services());
        window.findChild<QToolButton *>(u"backgroundColor"_s)->click();
        QCOMPARE(window.editor().tools().background(), (Rgba {.r = 1, .g = 2, .b = 3, .a = 255}));
    }

    void altPicksWhilePaintingButTheEraserStillErases()
    {
        World world;
        MainWindow window(world.services());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        CanvasView &canvas = window.canvas();
        const QPoint middle(canvas.width() / 2, canvas.height() / 2);
        QTest::mouseClick(&canvas, Qt::LeftButton, Qt::AltModifier, middle);
        QCOMPARE(window.editor().tools().foreground(), white);
        QVERIFY(!window.editor().canUndo());
        QTest::keyClick(&canvas, Qt::Key_E);
        QTest::mouseClick(&canvas, Qt::LeftButton, Qt::AltModifier, middle);
        QVERIFY(window.editor().canUndo());
    }

    void thePickerTakesTheColorThePictureShows()
    {
        World world;
        MainWindow window(world.services());
        window.resize(1000, 700);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        action(window, u"pickerAction"_s)->trigger();
        CanvasView &canvas = window.canvas();
        const QPoint middle(canvas.width() / 2, canvas.height() / 2);
        QTest::mouseClick(&canvas, Qt::LeftButton, {}, middle);
        // a folha do começo é branca
        QCOMPARE(window.editor().tools().foreground(), white);
        QVERIFY(!action(window, u"undoAction"_s)->isEnabled());
    }

    void theBucketFillsWithTheForegroundColorAndCanBeUndone()
    {
        World world;
        MainWindow window(world.services());
        window.resize(1000, 700);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTest::mouseClick(window.findChild<QToolButton *>(u"swatch3"_s), Qt::LeftButton);
        action(window, u"fillAction"_s)->trigger();
        QVERIFY(!window.findChild<QSpinBox *>(u"toolSize"_s)->isEnabled());
        QVERIFY(window.findChild<QSpinBox *>(u"toolTolerance"_s)->isEnabled());

        QSignalSpy changed(&window.editor(), &PictureEditor::historyChanged);
        CanvasView &canvas = window.canvas();
        QTest::mouseClick(
            &canvas, Qt::LeftButton, {}, QPoint(canvas.width() / 2, canvas.height() / 2));
        QVERIFY(changed.wait());

        const Rgba red {.r = 0xED, .g = 0x1C, .b = 0x24, .a = 255};
        QCOMPARE(window.editor().picture().layers().front().pixels.pixel(0, 0), red);
        QCOMPARE(window.editor().picture().layers().front().pixels.pixel(1919, 1079), red);
        action(window, u"undoAction"_s)->trigger();
        QCOMPARE(window.editor().picture().layers().front().pixels.pixel(0, 0), white);
    }

    void lettersThatShareToolsTakeTurns()
    {
        World world;
        MainWindow window(world.services());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const auto press = [&window](Qt::Key key, Qt::KeyboardModifiers modifiers = {}) {
            QTest::keyClick(&window.canvas(), key, modifiers);
            return window.editor().tools().tool();
        };
        QCOMPARE(press(Qt::Key_V), Tool::Move);
        QCOMPARE(press(Qt::Key_M), Tool::Marquee);
        QCOMPARE(press(Qt::Key_M), Tool::EllipseMarquee);
        QCOMPARE(press(Qt::Key_L), Tool::Lasso);
        QCOMPARE(press(Qt::Key_C), Tool::Crop);
        QCOMPARE(press(Qt::Key_I), Tool::Picker);
        QCOMPARE(press(Qt::Key_E), Tool::Eraser);
        QCOMPARE(press(Qt::Key_T), Tool::Text);
        QCOMPARE(press(Qt::Key_H), Tool::Hand);
        QCOMPARE(press(Qt::Key_Z), Tool::Zoom);
        QCOMPARE(press(Qt::Key_U), Tool::Line);
        QCOMPARE(press(Qt::Key_U), Tool::Rectangle);
        QCOMPARE(press(Qt::Key_U, Qt::ShiftModifier), Tool::Ellipse);
        QCOMPARE(press(Qt::Key_B), Tool::Brush);
        QCOMPARE(press(Qt::Key_B), Tool::Pencil);
        QCOMPARE(press(Qt::Key_B, Qt::ShiftModifier), Tool::Brush);
        QCOMPARE(press(Qt::Key_G), Tool::Fill);
        QCOMPARE(press(Qt::Key_G), Tool::Gradient);
        QVERIFY(action(window, u"gradientAction"_s)->isChecked());
    }

    void aRectangleIsDrawnByDraggingAndIsOneStep()
    {
        World world;
        MainWindow window(world.services());
        window.resize(1000, 700);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.canvas().actualSize();
        action(window, u"rectangleAction"_s)->trigger();
        window.findChild<QCheckBox *>(u"toolFilled"_s)->setChecked(true);
        CanvasView &canvas = window.canvas();
        const QPoint middle(canvas.width() / 2, canvas.height() / 2);
        QTest::mousePress(&canvas, Qt::LeftButton, {}, middle);
        QTest::mouseMove(&canvas, middle + QPoint(30, 20));
        QTest::mouseMove(&canvas, middle + QPoint(60, 40));
        QTest::mouseRelease(&canvas, Qt::LeftButton, {}, middle + QPoint(60, 40));

        QVERIFY(action(window, u"undoAction"_s)->isEnabled());
        const auto &pixels = window.editor().picture().layers().front().pixels;
        // em 100% a figura de 1920 × 1080 fica no meio da vista
        QCOMPARE(pixels.pixel(960 + 30, 540 + 20), black);
        QCOMPARE(pixels.pixel(960 + 80, 540 + 20), white);
    }

    void aGradientFillsTheLayerFromTheForegroundToTheBackground()
    {
        World world;
        MainWindow window(world.services());
        window.resize(1000, 700);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.canvas().actualSize();
        action(window, u"gradientAction"_s)->trigger();
        CanvasView &canvas = window.canvas();
        const QPoint middle(canvas.width() / 2, canvas.height() / 2);
        QTest::mousePress(&canvas, Qt::LeftButton, {}, middle - QPoint(100, 0));
        QTest::mouseMove(&canvas, middle + QPoint(100, 0));
        QTest::mouseRelease(&canvas, Qt::LeftButton, {}, middle + QPoint(100, 0));

        QVERIFY(action(window, u"undoAction"_s)->isEnabled());
        const auto &pixels = window.editor().picture().layers().front().pixels;
        QCOMPARE(pixels.pixel(0, 0), black);
        QCOMPARE(pixels.pixel(1919, 1079), white);
        action(window, u"undoAction"_s)->trigger();
        QVERIFY(!action(window, u"undoAction"_s)->isEnabled());
    }

    void theTextToolWritesWhereTheClickIsOnANewLayer()
    {
        World world;
        world.prompts.textAnswer = TextRequest {.text = u"Olá"_s, .size = 30, .bold = true};
        MainWindow window(world.services());
        window.resize(1000, 700);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.canvas().actualSize();
        window.findChild<QAction *>(u"toolKey_T"_s)->trigger();
        QCOMPARE(window.editor().tools().tool(), Tool::Text);
        CanvasView &canvas = window.canvas();
        QTest::mouseClick(
            &canvas, Qt::LeftButton, {}, QPoint(canvas.width() / 2, canvas.height() / 2));

        QCOMPARE(world.text.asked, std::string("Olá"));
        QCOMPARE(world.text.askedStyle.size, 30.0);
        QCOMPARE(layerNames(window), (QStringList {u"Olá"_s, u"Background"_s}));
        // o meio da vista cai a meio pixel de 960 conforme a largura do canvas em cada sistema
        QVERIFY(std::abs(window.editor().history().activeLayer().offsetX - 960) <= 1);
    }

    void draggingTheMarqueeSelectsAndAClickDeselects()
    {
        World world;
        MainWindow window(world.services());
        window.resize(1000, 700);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.canvas().actualSize();
        window.findChild<QAction *>(u"toolKey_M"_s)->trigger();
        QCOMPARE(window.editor().tools().tool(), Tool::Marquee);
        CanvasView &canvas = window.canvas();
        const QPoint middle(canvas.width() / 2, canvas.height() / 2);
        QTest::mousePress(&canvas, Qt::LeftButton, {}, middle);
        QTest::mouseMove(&canvas, middle + QPoint(40, 30));
        QTest::mouseRelease(&canvas, Qt::LeftButton, {}, middle + QPoint(40, 30));

        const click::domain::Selection *selection = window.editor().selection();
        QVERIFY(selection != nullptr);
        // o meio da vista cai a meio pixel de (960, 540) conforme o tamanho do canvas em cada
        // sistema
        // a caixa cresce até pixels inteiros: um começo no meio de um pixel ganha uma coluna
        QVERIFY(selection->bounds().width() == 40 || selection->bounds().width() == 41);
        QVERIFY(selection->bounds().height() == 30 || selection->bounds().height() == 31);
        QVERIFY(std::abs(selection->bounds().left - 960) <= 1);
        QVERIFY(std::abs(selection->bounds().top - 540) <= 1);
        QVERIFY(action(window, u"deleteSelectionAction"_s)->isEnabled());

        QTest::mouseClick(&canvas, Qt::LeftButton, {}, middle);
        QCOMPARE(window.editor().selection(), nullptr);
    }

    void selectAllInvertAndDeselect()
    {
        World world;
        const MainWindow window(world.services());
        action(window, u"selectAllAction"_s)->trigger();
        QVERIFY(window.editor().selection() != nullptr);
        action(window, u"invertSelectionAction"_s)->trigger();
        QCOMPARE(window.editor().selection(), nullptr);
        action(window, u"invertSelectionAction"_s)->trigger();
        QVERIFY(window.editor().selection() != nullptr);
        action(window, u"deselectAction"_s)->trigger();
        QCOMPARE(window.editor().selection(), nullptr);
    }

    void selectionAndHistoryKeysInvertFillUndoAndRedo()
    {
        World world;
        MainWindow window(world.services());
        window.openPicture(flatPicture());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        CanvasView &canvas = window.canvas();
        constexpr auto control = Qt::ControlModifier;
        const auto pixel = [&window] {
            return window.editor().history().activeLayer().pixels.pixel(0, 0);
        };
        QTest::keyClick(&canvas, Qt::Key_A, control);
        QVERIFY(window.editor().selection() != nullptr);
        QTest::keyClick(&canvas, Qt::Key_I, control | Qt::ShiftModifier);
        QCOMPARE(window.editor().selection(), nullptr);
        QTest::keyClick(&canvas, Qt::Key_A, control);
        QTest::keyClick(&canvas, Qt::Key_D, control);
        QCOMPARE(window.editor().selection(), nullptr);
        QVERIFY(!window.editor().canUndo());
        QTest::keyClick(&canvas, Qt::Key_Backspace, Qt::AltModifier);
        QCOMPARE(pixel(), black);
        QTest::keyClick(&canvas, Qt::Key_Z, control | Qt::AltModifier);
        QVERIFY(!window.editor().canUndo());
        QTest::keyClick(&canvas, Qt::Key_Backspace, control);
        QCOMPARE(pixel(), white);
        QTest::keyClick(&canvas, Qt::Key_Z, control);
        QCOMPARE(pixel(), Rgba {});
        QTest::keyClick(&canvas, Qt::Key_Z, control | Qt::ShiftModifier);
        QCOMPARE(pixel(), white);
        QTest::keyClick(&canvas, Qt::Key_F5, Qt::ShiftModifier);
        QCOMPARE(pixel(), black);
        QTest::keyClick(&canvas, Qt::Key_A, control);
        QTest::keyClick(&canvas, Qt::Key_Delete);
        QCOMPARE(pixel(), Rgba {});
        QTest::keyClick(&canvas, Qt::Key_Z, control);
        QCOMPARE(pixel(), black);
        QTest::keyClick(&canvas, Qt::Key_Y, control);
        QCOMPARE(pixel(), Rgba {});
    }

    void deleteAndFillWorkOnTheSelection()
    {
        World world;
        const MainWindow window(world.services());
        action(window, u"selectAllAction"_s)->trigger();
        action(window, u"deleteSelectionAction"_s)->trigger();
        QCOMPARE(window.editor().picture().layers().front().pixels.pixel(5, 5), Rgba {});
        action(window, u"fillForegroundAction"_s)->trigger();
        QCOMPARE(window.editor().picture().layers().front().pixels.pixel(5, 5), black);
        action(window, u"deselectAction"_s)->trigger();
        action(window, u"fillBackgroundAction"_s)->trigger();
        QCOMPARE(window.editor().picture().layers().front().pixels.pixel(1919, 0), white);
    }

    void eachPictureKeepsItsSelection()
    {
        World world;
        world.prompts.sizeAnswer = QSize(10, 10);
        const MainWindow window(world.services());
        action(window, u"selectAllAction"_s)->trigger();
        action(window, u"newAction"_s)->trigger();
        QCOMPARE(window.editor().selection(), nullptr);
        action(window, u"previousPictureAction"_s)->trigger();
        QVERIFY(window.editor().selection() != nullptr);
    }

    void aCopyPastedBackLandsWhereItCameFrom()
    {
        World world;
        MainWindow window(world.services());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        selectBox(window, {.left = 100, .top = 50, .right = 140, .bottom = 70});
        QTest::keyClick(&window.canvas(), Qt::Key_C, Qt::ControlModifier);
        QVERIFY(world.clipboard.held.has_value());
        QCOMPARE(world.clipboard.held->pixels.width(), 40);

        QTest::keyClick(&window.canvas(), Qt::Key_V, Qt::ControlModifier);
        const auto &active = window.editor().history().activeLayer();
        QCOMPARE(active.name, std::string("Layer 1"));
        QCOMPARE(active.offsetX, 100);
        QCOMPARE(active.offsetY, 50);
        QCOMPARE(active.pixels.pixel(0, 0), white);
    }

    void cutTakesTheSelectionOffTheLayer()
    {
        World world;
        MainWindow window(world.services());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        selectBox(window, {.left = 0, .top = 0, .right = 10, .bottom = 10});
        QTest::keyClick(&window.canvas(), Qt::Key_X, Qt::ControlModifier);
        QVERIFY(world.clipboard.held.has_value());
        QCOMPARE(window.editor().picture().layers().front().pixels.pixel(5, 5), Rgba {});
        QCOMPARE(window.editor().picture().layers().front().pixels.pixel(15, 5), white);
    }

    void aPictureFromElsewhereLandsInTheVisibleCorner()
    {
        World world;
        click::domain::RgbaImage dot(3, 2);
        world.clipboard.held = ClipboardImage {.pixels = dot, .mark = std::nullopt};
        const MainWindow window(world.services());
        action(window, u"pasteAction"_s)->trigger();
        QCOMPARE(window.editor().history().activeLayer().pixels.width(), 3);
        QCOMPARE(layerNames(window).size(), 2);
    }

    void pastingNothingSaysSo()
    {
        World world;
        const MainWindow window(world.services());
        action(window, u"pasteAction"_s)->trigger();
        QCOMPARE(layerNames(window).size(), 1);
        QVERIFY(!window.statusBar()->currentMessage().isEmpty());
    }

    void ctrlJMakesALayerOfTheSelection()
    {
        World world;
        const MainWindow window(world.services());
        selectBox(window, {.left = 10, .top = 10, .right = 30, .bottom = 20});
        action(window, u"duplicateLayerAction"_s)->trigger();
        const auto &active = window.editor().history().activeLayer();
        QCOMPARE(active.bounds(),
            (click::domain::PixelRect {.left = 10, .top = 10, .right = 30, .bottom = 20}));
    }

    void thePictureIsCroppedToTheSelection()
    {
        World world;
        const MainWindow window(world.services());
        selectBox(window, {.left = 10, .top = 20, .right = 110, .bottom = 70});
        action(window, u"cropToSelectionAction"_s)->trigger();
        QCOMPARE(window.editor().picture().width(), 100);
        QCOMPARE(window.editor().picture().height(), 50);
        QCOMPARE(window.editor().picture().layers().front().offsetX, -10);
        QCOMPARE(window.editor().selection(), nullptr);
        action(window, u"undoAction"_s)->trigger();
        QCOMPARE(window.editor().picture().width(), 1920);
    }

    void zoomAndLayerCommandsAreReachableInAShortWindow()
    {
        World world({"pt-BR"});
        MainWindow window(world.services());
        window.resize(950, 650);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *tools = window.findChild<QToolBar *>(u"toolBar"_s);
        QWidget *zoom = tools->widgetForAction(action(window, u"zoomToolAction"_s));
        QVERIFY(zoom->isVisible());
        QTest::mouseClick(zoom, Qt::LeftButton);
        QCOMPARE(window.editor().tools().tool(), Tool::Zoom);
        QCOMPARE(window.findChild<QLabel *>(u"currentTool"_s)->text(), u"Zoom"_s);

        auto *buttons = window.findChild<QToolBar *>(u"layerButtons"_s);
        QTest::mouseClick(
            buttons->widgetForAction(action(window, u"newLayerAction"_s)), Qt::LeftButton);
        QTest::mouseClick(
            buttons->widgetForAction(action(window, u"lowerLayerAction"_s)), Qt::LeftButton);
        QCOMPARE(window.editor().history().activeLayerIndex(), std::size_t {0});
        QCOMPARE(window.editor().picture().layers().front().name, std::string("Camada 1"));
    }

    void theStatusBarControlsTheCurrentPicture()
    {
        World world;
        MainWindow window(world.services());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *dimensions = window.findChild<QLabel *>(u"pictureDimensions"_s);
        QCOMPARE(dimensions->text(), u"1920 × 1080 px"_s);
        window.openPicture(flatPicture());
        QCOMPARE(dimensions->text(), u"30 × 20 px"_s);
        window.canvas().actualSize();
        for (QToolButton *button : window.statusBar()->findChildren<QToolButton *>()) {
            if (button->defaultAction() == action(window, u"zoomInAction"_s)) {
                QTest::mouseClick(button, Qt::LeftButton);
            }
        }
        QCOMPARE(window.canvas().zoom(), 1.5);
        QCOMPARE(window.findChild<QLabel *>(u"zoomPercent"_s)->text(), u"150%"_s);
    }

    void theToolBarHasEveryToolWithItsKey()
    {
        World world;
        const MainWindow window(world.services());
        auto *bar = window.findChild<QToolBar *>(u"toolBar"_s);
        QVERIFY(bar != nullptr);
        QCOMPARE(
            bar->actions().size(), static_cast<qsizetype>(click::application::toolOrder.size()));
        QCOMPARE(action(window, u"brushAction"_s)->toolTip(), u"Brush (B)"_s);
        QVERIFY(!action(window, u"handAction"_s)->icon().isNull());
    }

    void theZoomToolZoomsInAndWithAltOut()
    {
        World world;
        MainWindow window(world.services());
        window.resize(1000, 700);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.canvas().actualSize();
        window.findChild<QAction *>(u"toolKey_Z"_s)->trigger();
        CanvasView &canvas = window.canvas();
        const QPoint middle(canvas.width() / 2, canvas.height() / 2);
        QTest::mouseClick(&canvas, Qt::LeftButton, {}, middle);
        QVERIFY(canvas.zoom() > 1);
        QTest::mouseClick(&canvas, Qt::LeftButton, Qt::AltModifier, middle);
        QTest::mouseClick(&canvas, Qt::LeftButton, Qt::AltModifier, middle);
        QVERIFY(canvas.zoom() < 1);
        QVERIFY(!action(window, u"undoAction"_s)->isEnabled());
    }

    void theHandMovesThePictureInsteadOfPainting()
    {
        World world;
        MainWindow window(world.services());
        window.resize(1000, 700);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.canvas().actualSize();
        window.findChild<QAction *>(u"toolKey_H"_s)->trigger();
        CanvasView &canvas = window.canvas();
        const QPoint middle(canvas.width() / 2, canvas.height() / 2);
        const double before = canvas.viewport().origin().x;
        QTest::mousePress(&canvas, Qt::LeftButton, {}, middle);
        QTest::mouseMove(&canvas, middle + QPoint(50, 0));
        QTest::mouseRelease(&canvas, Qt::LeftButton, {}, middle + QPoint(50, 0));
        QCOMPARE(canvas.viewport().origin().x, before + 50);
        QTest::keyClick(&canvas, Qt::Key_B);
        QTest::keyPress(&canvas, Qt::Key_Space);
        QTest::mousePress(&canvas, Qt::LeftButton, {}, middle);
        QTest::mouseMove(&canvas, middle - QPoint(50, 0));
        QTest::mouseRelease(&canvas, Qt::LeftButton, {}, middle - QPoint(50, 0));
        QTest::keyRelease(&canvas, Qt::Key_Space);
        QCOMPARE(canvas.viewport().origin().x, before);
        QVERIFY(!action(window, u"undoAction"_s)->isEnabled());
    }

    void theMoveToolDragsTheActiveLayer()
    {
        World world;
        MainWindow window(world.services());
        window.resize(1000, 700);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.canvas().actualSize();
        window.findChild<QAction *>(u"toolKey_V"_s)->trigger();
        QCOMPARE(window.editor().tools().tool(), Tool::Move);
        CanvasView &canvas = window.canvas();
        const QPoint middle(canvas.width() / 2, canvas.height() / 2);
        QTest::mousePress(&canvas, Qt::LeftButton, {}, middle);
        QTest::mouseMove(&canvas, middle + QPoint(30, 12));
        QTest::mouseRelease(&canvas, Qt::LeftButton, {}, middle + QPoint(30, 12));
        QCOMPARE(window.editor().history().activeLayer().offsetX, 30);
        QCOMPARE(window.editor().history().activeLayer().offsetY, 12);
        action(window, u"undoAction"_s)->trigger();
        QCOMPARE(window.editor().history().activeLayer().offsetX, 0);
    }

    void arrowsNudgeTheLayerOnlyWithTheMoveTool()
    {
        World world;
        MainWindow window(world.services());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        CanvasView &canvas = window.canvas();
        QTest::keyClick(&canvas, Qt::Key_Right);
        QCOMPARE(window.editor().history().activeLayer().offsetX, 0);
        window.findChild<QAction *>(u"toolKey_V"_s)->trigger();
        QTest::keyClick(&canvas, Qt::Key_Right);
        QTest::keyClick(&canvas, Qt::Key_Down, Qt::ShiftModifier);
        QCOMPARE(window.editor().history().activeLayer().offsetX, 1);
        QCOMPARE(window.editor().history().activeLayer().offsetY, 10);
    }

    void theCropToolCutsWithEnterAndLetsGoWithEscape()
    {
        World world;
        MainWindow window(world.services());
        window.resize(1000, 700);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.canvas().actualSize();
        window.findChild<QAction *>(u"toolKey_C"_s)->trigger();
        CanvasView &canvas = window.canvas();
        const QPoint middle(canvas.width() / 2, canvas.height() / 2);
        const auto drag = [&canvas, middle] {
            QTest::mousePress(&canvas, Qt::LeftButton, {}, middle);
            QTest::mouseMove(&canvas, middle + QPoint(100, 60));
            QTest::mouseRelease(&canvas, Qt::LeftButton, {}, middle + QPoint(100, 60));
        };
        drag();
        QVERIFY(window.editor().cropBox().has_value());
        QTest::keyClick(&canvas, Qt::Key_Escape);
        QVERIFY(!window.editor().cropBox().has_value());
        QCOMPARE(window.editor().picture().width(), 1920);

        drag();
        QTest::keyClick(&canvas, Qt::Key_Return);
        QVERIFY(std::abs(window.editor().picture().width() - 100) <= 1);
        QVERIFY(std::abs(window.editor().picture().height() - 60) <= 1);
        QVERIFY(!window.editor().cropBox().has_value());
    }

    void resizeAsksTheSizeAndStretches()
    {
        World world;
        world.prompts.resizeAnswer = ResizeRequest {.size = QSize(960, 540), .stretch = true};
        MainWindow window(world.services());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTest::keyClick(&window.canvas(), Qt::Key_I, Qt::ControlModifier | Qt::AltModifier);
        QCOMPARE(window.editor().picture().width(), 960);
        QCOMPARE(window.editor().picture().layers().front().pixels.width(), 960);
    }

    void rotatingAndFlippingTurnThePicture()
    {
        World world;
        const MainWindow window(world.services());
        action(window, u"rotateRightAction"_s)->trigger();
        QCOMPARE(window.editor().picture().width(), 1080);
        action(window, u"rotateLeftAction"_s)->trigger();
        QCOMPARE(window.editor().picture().width(), 1920);
        action(window, u"flipHorizontalAction"_s)->trigger();
        action(window, u"flipVerticalAction"_s)->trigger();
        QCOMPARE(window.editor().picture().height(), 1080);
        QVERIFY(action(window, u"undoAction"_s)->isEnabled());
    }

    void freeTransformMovesWhatWasLiftedAndEnterAppliesIt()
    {
        World world;
        MainWindow window(world.services());
        window.resize(1000, 700);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.canvas().actualSize();
        selectBox(window, {.left = 900, .top = 500, .right = 1000, .bottom = 600});
        QTest::keyClick(&window.canvas(), Qt::Key_T, Qt::ControlModifier);
        QVERIFY(window.editor().transform() != nullptr);

        CanvasView &canvas = window.canvas();
        const QPoint middle(canvas.width() / 2, canvas.height() / 2);
        // de dentro da caixa, arrastar move
        QTest::mousePress(&canvas, Qt::LeftButton, {}, middle);
        QTest::mouseMove(&canvas, middle + QPoint(200, 0));
        QTest::mouseRelease(&canvas, Qt::LeftButton, {}, middle + QPoint(200, 0));
        QTest::keyClick(&canvas, Qt::Key_Return);

        QCOMPARE(window.editor().transform(), nullptr);
        const auto &pixels = window.editor().picture().layers().front().pixels;
        QCOMPARE(pixels.pixel(950, 550), Rgba {});
        QCOMPARE(pixels.pixel(1150, 550), white);
        // a seleção foi junto
        QVERIFY(std::abs(window.editor().selection()->bounds().left - 1100) <= 1);
        action(window, u"undoAction"_s)->trigger();
        QCOMPARE(window.editor().picture().layers().front().pixels.pixel(950, 550), white);
    }

    void escapeGivesUpTheTransformAndThenTheSelection()
    {
        World world;
        MainWindow window(world.services());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        selectBox(window, {.left = 0, .top = 0, .right = 10, .bottom = 10});
        action(window, u"transformAction"_s)->trigger();
        QTest::keyClick(&window.canvas(), Qt::Key_Right, Qt::ShiftModifier);
        QTest::keyClick(&window.canvas(), Qt::Key_Escape);
        QCOMPARE(window.editor().transform(), nullptr);
        QVERIFY(!action(window, u"undoAction"_s)->isEnabled());
        QVERIFY(window.editor().selection() != nullptr);
        QTest::keyClick(&window.canvas(), Qt::Key_Escape);
        QCOMPARE(window.editor().selection(), nullptr);
    }

    void changingTheToolAppliesTheTransform()
    {
        World world;
        MainWindow window(world.services());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        selectBox(window, {.left = 0, .top = 0, .right = 10, .bottom = 10});
        action(window, u"transformAction"_s)->trigger();
        QTest::keyClick(&window.canvas(), Qt::Key_Right, Qt::ShiftModifier);
        action(window, u"pencilAction"_s)->trigger();
        QCOMPARE(window.editor().transform(), nullptr);
        QCOMPARE(window.editor().picture().layers().front().pixels.pixel(15, 5), white);
        QCOMPARE(window.editor().picture().layers().front().pixels.pixel(2, 5), Rgba {});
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

    // uma seleção retangular como a arrastada daria
    static void selectBox(const MainWindow &window, const click::domain::PixelRect &box)
    {
        window.editor().select(click::domain::Selection::rectangle(
            window.editor().picture().width(), window.editor().picture().height(), box));
    }

    static QTabBar *tabs(const MainWindow &window)
    {
        return window.findChild<QTabBar *>(u"pictureTabs"_s);
    }

    static QStringList tabNames(const MainWindow &window)
    {
        QStringList names;
        for (int index = 0; index < tabs(window)->count(); ++index) {
            names << tabs(window)->tabText(index);
        }
        return names;
    }

    static QListWidget *list(const MainWindow &window)
    {
        return window.findChild<QListWidget *>(u"layerList"_s);
    }

    // como o painel mostra: a de cima primeiro
    static QStringList layerNames(const MainWindow &window)
    {
        QStringList names;
        for (int row = 0; row < list(window)->count(); ++row) {
            names << list(window)->item(row)->text();
        }
        return names;
    }
};

QTEST_MAIN(MainWindowTest)
#include "tst_main_window.moc"
