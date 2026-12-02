#include "domain/rgba_image.h"

#include <QTest>

using namespace click::domain;

class RgbaImageTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void isBornTransparent()
    {
        const RgbaImage image(3, 2);
        QCOMPARE(image.width(), 3);
        QCOMPARE(image.height(), 2);
        QCOMPARE(image.bytes().size(), std::size_t {24});
        QCOMPARE(image.pixel(2, 1), Rgba {});
        QVERIFY(image.hasTransparency());
    }

    void keepsEachPixelWhereItWasPut()
    {
        RgbaImage image(3, 2);
        const Rgba color {.r = 10, .g = 20, .b = 30, .a = 40};

        image.setPixel(1, 1, color);

        QCOMPARE(image.pixel(1, 1), color);
        QCOMPARE(image.pixel(0, 1), Rgba {});
        QCOMPARE(image.pixel(1, 0), Rgba {});
        // RGBA, linha a linha: o pixel (1, 1) de uma imagem de 3 de largura começa no byte 16
        QCOMPARE(image.bytes()[16], std::uint8_t {10});
        QCOMPARE(image.bytes()[19], std::uint8_t {40});
    }

    void knowsWhatIsInside()
    {
        const RgbaImage image(3, 2);
        QVERIFY(image.contains(0, 0));
        QVERIFY(image.contains(2, 1));
        QVERIFY(!image.contains(3, 0));
        QVERIFY(!image.contains(0, 2));
        QVERIFY(!image.contains(-1, 0));
        QVERIFY(!image.contains(0, -1));
    }

    void filledWithAnOpaqueColorHasNoTransparency()
    {
        RgbaImage image(4, 4);
        image.fill({.r = 255, .g = 255, .b = 255, .a = 255});
        QVERIFY(!image.hasTransparency());

        image.setPixel(3, 3, {.r = 255, .g = 255, .b = 255, .a = 254});
        QVERIFY(image.hasTransparency());
    }
};

QTEST_APPLESS_MAIN(RgbaImageTest)
#include "tst_rgba_image.moc"
