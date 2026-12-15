#include "application/picture_source.h"

#include <QTest>

using namespace click::application;
using namespace click::domain;

namespace {

Document flat()
{
    return {2, 2, {{.id = 1, .name = "Layer", .pixels = TiledImage::transparent(2, 2)}}};
}

Document layered()
{
    return {2, 2,
        {{.id = 1, .name = "A", .pixels = TiledImage::transparent(2, 2)},
            {.id = 2, .name = "B", .pixels = TiledImage::transparent(2, 2)}}};
}

} // namespace

class PictureSourceTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void aFileOpenedWholeIsSavedOverItself()
    {
        const PictureSource source = openedFrom("/pictures/photo.JPG", ReadLoss::None);
        QCOMPARE(source.name, std::string("photo.JPG"));
        QCOMPARE(source.format, SaveFormat::Jpeg);
        QCOMPARE(savePathOf(source, flat()),
            std::optional<std::filesystem::path>("/pictures/photo.JPG"));
    }

    void aFormatTheAppDoesNotSaveBecomesANewPng()
    {
        const PictureSource source = openedFrom("/pictures/cat.gif", ReadLoss::None);
        QCOMPARE(source.format, SaveFormat::Png);
        QCOMPARE(savePathOf(source, flat()), std::nullopt);
    }

    void aPsdThatDidNotOpenWholeIsNeverSavedOver()
    {
        const PictureSource simplified = openedFrom("/pictures/art.psd", ReadLoss::Simplified);
        QCOMPARE(savePathOf(simplified, layered()), std::nullopt);
        QCOMPARE(simplified.format, SaveFormat::Psd);
        const PictureSource flattened = openedFrom("/pictures/art.psd", ReadLoss::Flattened);
        QCOMPARE(savePathOf(flattened, flat()), std::nullopt);
    }

    void aFlatFileThatGotLayersAsksForAPsd()
    {
        const PictureSource source = openedFrom("/pictures/photo.png", ReadLoss::None);
        QCOMPARE(savePathOf(source, layered()), std::nullopt);
        QCOMPARE(saveAsFormatOf(source, layered()), SaveFormat::Psd);
        QCOMPARE(saveAsFormatOf(source, flat()), SaveFormat::Png);
    }

    void aNewPictureAsksWhereToGo()
    {
        const PictureSource source;
        QCOMPARE(savePathOf(source, flat()), std::nullopt);
        QCOMPARE(
            suggestedFileName(source, SaveFormat::Psd, "Untitled"), std::string("Untitled.psd"));
    }

    void theSuggestedNameKeepsTheNameAndTakesTheExtensionOfTheFormat()
    {
        const PictureSource source {
            .name = "trip.2024.png", .path = std::nullopt, .format = SaveFormat::Png};
        QCOMPARE(
            suggestedFileName(source, SaveFormat::Jpeg, "Untitled"), std::string("trip.2024.jpg"));
    }

    void theTypedExtensionChoosesTheFormat()
    {
        QCOMPARE(locate("/pictures/a.JPEG", SaveFormat::Png),
            (SaveLocation {.path = "/pictures/a.JPEG", .format = SaveFormat::Jpeg}));
    }

    void withoutAnExtensionTheChosenTypeIsAdded()
    {
        QCOMPARE(locate("/pictures/a", SaveFormat::Bmp),
            (SaveLocation {.path = "/pictures/a.bmp", .format = SaveFormat::Bmp}));
        QCOMPARE(locate("/pictures/a.gif", SaveFormat::Png),
            (SaveLocation {.path = "/pictures/a.gif.png", .format = SaveFormat::Png}));
    }

    void onlyAPsdOrASingleLayerKeepsEverything()
    {
        QVERIFY(keepsEverything(SaveFormat::Psd, layered()));
        QVERIFY(keepsEverything(SaveFormat::Png, flat()));
        QVERIFY(!keepsEverything(SaveFormat::Png, layered()));
    }
};

QTEST_GUILESS_MAIN(PictureSourceTest)
#include "tst_picture_source.moc"
