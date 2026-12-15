#include "application/image_commands.h"

#include <QTest>

using namespace click::application;
using namespace click::domain;

namespace {

constexpr Rgba red {.r = 255, .g = 0, .b = 0, .a = 255};

// 10 × 4 com uma camada de 2 × 2 em (6, 1).
Document picture()
{
    return {10, 4,
        {{.id = 1, .name = "Back", .pixels = TiledImage::transparent(10, 4)},
            {.id = 2,
                .name = "Dot",
                .pixels = TiledImage::filled(2, 2, red),
                .offsetX = 6,
                .offsetY = 1}}};
}

} // namespace

class ImageCommandsTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void stretchingScalesEveryLayerAndItsPlace()
    {
        PictureHistory history(picture());
        SequentialWorkers workers;
        QVERIFY(resizePicture(history, workers, 20, 8, true));
        const Layer &dot = history.picture().layers().back();
        QCOMPARE(history.picture().width(), 20);
        QCOMPARE(dot.bounds(), (PixelRect {.left = 12, .top = 2, .right = 16, .bottom = 6}));
        QCOMPARE(dot.pixels.pixel(1, 1), red);
    }

    void withoutStretchingOnlyTheSheetChanges()
    {
        PictureHistory history(picture());
        SequentialWorkers workers;
        QVERIFY(resizePicture(history, workers, 5, 4, false));
        QCOMPARE(history.picture().width(), 5);
        QCOMPARE(history.picture().layers().back().bounds().left, 6);
        QVERIFY(!resizePicture(history, workers, 5, 4, true));
        QVERIFY(!resizePicture(history, workers, 0, 4, true));
    }

    void aQuarterTurnSwapsTheSidesAndCarriesTheLayers()
    {
        PictureHistory history(picture());
        SequentialWorkers workers;
        QVERIFY(turnPicture(history, workers, Turn::Right));
        QCOMPARE(history.picture().width(), 4);
        QCOMPARE(history.picture().height(), 10);
        QCOMPARE(history.picture().layers().back().bounds(),
            (PixelRect {.left = 1, .top = 6, .right = 3, .bottom = 8}));
        QVERIFY(turnPicture(history, workers, Turn::Left));
        QCOMPARE(history.picture().layers().back().bounds(),
            (PixelRect {.left = 6, .top = 1, .right = 8, .bottom = 3}));
    }

    void flippingMirrorsThePlaceOfTheLayers()
    {
        PictureHistory history(picture());
        SequentialWorkers workers;
        QVERIFY(turnPicture(history, workers, Turn::FlipHorizontal));
        QCOMPARE(history.picture().layers().back().bounds().left, 2);
        QVERIFY(turnPicture(history, workers, Turn::FlipVertical));
        QCOMPARE(history.picture().layers().back().bounds().top, 1);
    }
};

QTEST_GUILESS_MAIN(ImageCommandsTest)
#include "tst_image_commands.moc"
