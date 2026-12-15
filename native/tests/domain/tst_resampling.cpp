#include "domain/resampling.h"

#include <QTest>

using namespace click::domain;

namespace {

constexpr Rgba red {.r = 255, .g = 0, .b = 0, .a = 255};
constexpr Rgba blue {.r = 0, .g = 0, .b = 255, .a = 255};

// 2 × 1: vermelho à esquerda, azul à direita.
RgbaImage pair()
{
    RgbaImage image(2, 1);
    image.setPixel(0, 0, red);
    image.setPixel(1, 0, blue);
    return image;
}

} // namespace

class ResamplingTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void halvingAveragesThePixels()
    {
        const RgbaImage half = scaled(pair(), 1, 1);
        QCOMPARE(half.pixel(0, 0), (Rgba {.r = 128, .g = 0, .b = 128, .a = 255}));
    }

    void growingKeepsTheEndsAndBlendsBetween()
    {
        const RgbaImage wide = scaled(pair(), 8, 1);
        QCOMPARE(wide.pixel(0, 0), red);
        QCOMPARE(wide.pixel(7, 0), blue);
        QVERIFY(wide.pixel(4, 0).r > 0 && wide.pixel(4, 0).b > 0);
    }

    void aClearPixelDoesNotStainItsNeighbour()
    {
        RgbaImage image(2, 1);
        image.setPixel(0, 0, red);
        // transparente, mas guardando azul nos canais
        image.setPixel(1, 0, {.r = 0, .g = 0, .b = 255, .a = 0});
        const RgbaImage half = scaled(image, 1, 1);
        QCOMPARE(half.pixel(0, 0), (Rgba {.r = 255, .g = 0, .b = 0, .a = 128}));
    }

    void theSameSizeIsACopy() { QCOMPARE(scaled(pair(), 2, 1).pixel(1, 0), blue); }

    void quarterTurnsAndFlipsMoveEveryPixel()
    {
        const RgbaImage right = turned(pair(), Turn::Right);
        QCOMPARE(right.width(), 1);
        QCOMPARE(right.height(), 2);
        QCOMPARE(right.pixel(0, 0), red);
        QCOMPARE(right.pixel(0, 1), blue);
        const RgbaImage left = turned(pair(), Turn::Left);
        QCOMPARE(left.pixel(0, 0), blue);
        QCOMPARE(turned(pair(), Turn::FlipHorizontal).pixel(0, 0), blue);
        QCOMPARE(turned(pair(), Turn::FlipVertical).pixel(0, 0), red);
    }
};

QTEST_GUILESS_MAIN(ResamplingTest)
#include "tst_resampling.moc"
