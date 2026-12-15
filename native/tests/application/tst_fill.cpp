#include "application/fill.h"

#include <QTest>

using namespace click::application;
using namespace click::domain;

namespace {

constexpr Rgba white {.r = 255, .g = 255, .b = 255, .a = 255};
constexpr Rgba red {.r = 255, .g = 0, .b = 0, .a = 255};
constexpr Rgba black {.r = 0, .g = 0, .b = 0, .a = 255};

// Uma folha branca de 6 × 4 com uma parede preta na coluna 3.
Layer walled()
{
    RgbaImage image(6, 4);
    for (int y = 0; y < 4; ++y) {
        for (int x = 0; x < 6; ++x) {
            image.setPixel(x, y, x == 3 ? black : white);
        }
    }
    return {.id = 1, .name = "Layer", .pixels = TiledImage::fromImage(image)};
}

} // namespace

class FillTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void theAreaStopsAtAnotherColor()
    {
        const Layer layer = walled();
        const Document picture(6, 4, {layer});
        const auto filled = filledLayer(picture, layer, 0, 0, red, 1, 32);
        QVERIFY(filled.has_value());
        QCOMPARE(filled->pixels.pixel(2, 3), red);
        QCOMPARE(filled->pixels.pixel(3, 0), black);
        QCOMPARE(filled->pixels.pixel(5, 0), white);
    }

    void opacityLetsThePixelsBelowShowThrough()
    {
        const Layer layer = walled();
        const Document picture(6, 4, {layer});
        const auto filled = filledLayer(picture, layer, 5, 0, black, 0.5, 32);
        QVERIFY(filled.has_value());
        QCOMPARE(filled->pixels.pixel(5, 0).r, std::uint8_t {127});
        QCOMPARE(filled->pixels.pixel(5, 0).a, std::uint8_t {255});
    }

    void aSmallLayerGrowsToTakeTheFill()
    {
        const Layer layer {.id = 1,
            .name = "Small",
            .pixels = TiledImage::filled(2, 2, white),
            .offsetX = 1,
            .offsetY = 1};
        const Document picture(5, 5, {layer});
        const auto filled = filledLayer(picture, layer, 4, 4, red, 1, 0);
        QVERIFY(filled.has_value());
        QCOMPARE(filled->bounds(), (PixelRect {.left = 0, .top = 0, .right = 5, .bottom = 5}));
        QCOMPARE(filled->pixels.pixel(0, 0), red);
        QCOMPARE(filled->pixels.pixel(1, 1), white);
    }

    void nothingIsFilledOutsideThePictureOrOnAHiddenLayer()
    {
        Layer layer = walled();
        const Document picture(6, 4, {layer});
        QCOMPARE(filledLayer(picture, layer, 6, 0, red, 1, 32), std::nullopt);
        QCOMPARE(filledLayer(picture, layer, -1, 0, red, 1, 32), std::nullopt);
        layer.visible = false;
        QCOMPARE(filledLayer(picture, layer, 0, 0, red, 1, 32), std::nullopt);
    }
};

QTEST_GUILESS_MAIN(FillTest)
#include "tst_fill.moc"
