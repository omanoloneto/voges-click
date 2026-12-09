#include "application/save_format.h"

#include <QTest>

using namespace click::application;

class SaveFormatTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void knowsTheFormatOfAFileName()
    {
        QCOMPARE(saveFormatOf("drawing.PNG"), std::optional {SaveFormat::Png});
        QCOMPARE(saveFormatOf("photo.jpeg"), std::optional {SaveFormat::Jpeg});
        QCOMPARE(saveFormatOf("photo.jpg"), std::optional {SaveFormat::Jpeg});
        QCOMPARE(saveFormatOf("old.bmp"), std::optional {SaveFormat::Bmp});
        QCOMPARE(saveFormatOf("layers.Psd"), std::optional {SaveFormat::Psd});
        QCOMPARE(saveFormatOf("animation.gif"), std::nullopt);
        QCOMPARE(saveFormatOf("no extension"), std::nullopt);
        QCOMPARE(saveFormatOf("folder.png/picture"), std::nullopt);
    }

    void onlyPsdKeepsLayersAndOnlyPsdAndPngKeepTransparency()
    {
        QVERIFY(keepsLayers(SaveFormat::Psd));
        QVERIFY(!keepsLayers(SaveFormat::Png));
        QVERIFY(keepsTransparency(SaveFormat::Png));
        QVERIFY(!keepsTransparency(SaveFormat::Jpeg));
        QVERIFY(!keepsTransparency(SaveFormat::Bmp));
    }

    void everyFormatSavedCanBeOpened()
    {
        for (const SaveFormat format : saveFormats) {
            QVERIFY(std::ranges::find(openableExtensions, extensionOf(format))
                != openableExtensions.end());
            QCOMPARE(saveFormatOf(std::string("picture.") + std::string(extensionOf(format))),
                std::optional {format});
        }
    }
};

QTEST_APPLESS_MAIN(SaveFormatTest)
#include "tst_save_format.moc"
