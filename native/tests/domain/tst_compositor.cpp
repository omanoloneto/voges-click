#include "domain/compositor.h"

#include <QTest>

using namespace click::domain;

namespace {

constexpr Rgba clear {};
constexpr Rgba white {.r = 255, .g = 255, .b = 255, .a = 255};
constexpr Rgba red {.r = 255, .g = 0, .b = 0, .a = 255};
constexpr Rgba blue {.r = 0, .g = 0, .b = 255, .a = 255};
constexpr Rgba gray {.r = 128, .g = 128, .b = 128, .a = 255};

Layer layer(int id, int width, int height, Rgba color)
{
    return {.id = id, .name = "Layer", .pixels = TiledImage::filled(width, height, color)};
}

Layer placed(Layer moved, int x, int y)
{
    moved.offsetX = x;
    moved.offsetY = y;
    return moved;
}

// Um xadrez de quadrados de 10 px, para que cada lugar da figura tenha a sua cor.
Layer checkered(int id, int width, int height)
{
    RgbaImage image(width, height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const auto shade = static_cast<std::uint8_t>((x * 7 + y * 13) % 256);
            image.setPixel(x, y,
                (x / 10 + y / 10) % 2 == 0 ? Rgba {.r = shade, .g = 40, .b = 200, .a = 255}
                                           : clear);
        }
    }
    return {.id = id, .name = "Layer", .pixels = TiledImage::fromImage(image)};
}

} // namespace

class CompositorTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void onePixelIsWhatAllTheLayersShowThere()
    {
        Layer top = placed(layer(2, 2, 2, red), 1, 1);
        top.opacity = 0.5;
        const Document picture(4, 4, {layer(1, 4, 4, blue), top});
        QCOMPARE(shownAt(picture, 0, 0), blue);
        QCOMPARE(shownAt(picture, 2, 2),
            composite(picture, {.left = 2, .top = 2, .right = 3, .bottom = 3}).pixel(0, 0));
        QCOMPARE(shownAt(picture, 2, 2).r, std::uint8_t {128});
    }

    void oneLayerShowsItsPixels()
    {
        const Document document(40, 30, {layer(1, 40, 30, red)});
        const RgbaImage shown = flattened(document);
        QCOMPARE(shown.width(), 40);
        QCOMPARE(shown.height(), 30);
        QCOMPARE(shown.pixel(0, 0), red);
        QCOMPARE(shown.pixel(39, 29), red);
    }

    void whereNoLayerPaintsThePictureIsSeeThrough()
    {
        const Document document(40, 30, {placed(layer(1, 10, 10, red), 5, 5)});
        const RgbaImage shown = flattened(document);
        QCOMPARE(shown.pixel(4, 5), clear);
        QCOMPARE(shown.pixel(5, 5), red);
        QCOMPARE(shown.pixel(14, 14), red);
        QCOMPARE(shown.pixel(15, 14), clear);
    }

    void theUpperLayerCoversTheLowerOne()
    {
        const Document document(
            40, 30, {layer(1, 40, 30, red), placed(layer(2, 10, 10, blue), 20, 10)});
        const RgbaImage shown = flattened(document);
        QCOMPARE(shown.pixel(19, 10), red);
        QCOMPARE(shown.pixel(20, 10), blue);
    }

    void aHiddenLayerDoesNotShow()
    {
        Layer hidden = layer(2, 40, 30, blue);
        hidden.visible = false;
        const Document document(40, 30, {layer(1, 40, 30, red), hidden});
        QCOMPARE(flattened(document).pixel(3, 3), red);
    }

    void opacityLetsTheLowerLayerThrough()
    {
        Layer faded = layer(2, 40, 30, blue);
        faded.opacity = 0.5;
        const Document document(40, 30, {layer(1, 40, 30, red), faded});
        QCOMPARE(flattened(document).pixel(3, 3), (Rgba {.r = 127, .g = 0, .b = 128, .a = 255}));
    }

    void aModeMixesWithTheLayersBelow()
    {
        Layer multiplied = layer(3, 40, 30, gray);
        multiplied.blend = BlendMode::Multiply;
        const Document document(
            40, 30, {layer(1, 40, 30, white), placed(layer(2, 10, 30, red), 0, 0), multiplied});
        const RgbaImage shown = flattened(document);
        QCOMPARE(shown.pixel(5, 5), (Rgba {.r = 128, .g = 0, .b = 0, .a = 255}));
        QCOMPARE(shown.pixel(15, 5), gray);
    }

    void aModeOverNothingShowsTheLayerAsItIs()
    {
        Layer multiplied = layer(1, 40, 30, gray);
        multiplied.blend = BlendMode::Multiply;
        QCOMPARE(flattened(Document(40, 30, {multiplied})).pixel(5, 5), gray);
    }

    void aLayerBiggerThanThePictureIsCutAtItsEdges()
    {
        Layer big = placed(checkered(1, 300, 280), -37, -260);
        const Document document(40, 30, {big});
        const RgbaImage shown = flattened(document);
        for (int y = 0; y < 30; ++y) {
            for (int x = 0; x < 40; ++x) {
                if (y < 20) {
                    QCOMPARE(shown.pixel(x, y), big.pixels.pixel(x + 37, y + 260));
                } else {
                    QCOMPARE(shown.pixel(x, y), clear);
                }
            }
        }
    }

    // A região suja: só o pedaço pedido é refeito, e ele sai igual ao da figura inteira.
    void anAreaComesOutAsThatPartOfTheWholePicture()
    {
        Layer faded = placed(checkered(2, 300, 300), 100, -20);
        faded.opacity = 0.6;
        Layer screened = placed(layer(3, 80, 500, gray), 230, 0);
        screened.blend = BlendMode::Screen;
        const Document document(600, 300, {layer(1, 600, 300, white), faded, screened});
        const RgbaImage whole = flattened(document);

        // atravessa a borda entre dois tiles nas duas direções
        const PixelRect area {.left = 200, .top = 180, .right = 330, .bottom = 290};
        const RgbaImage part = composite(document, area);

        QCOMPARE(part.width(), 130);
        QCOMPARE(part.height(), 110);
        for (int y = 0; y < part.height(); ++y) {
            for (int x = 0; x < part.width(); ++x) {
                QCOMPARE(part.pixel(x, y), whole.pixel(x + area.left, y + area.top));
            }
        }
    }

    void aLayerOutsideTheAreaIsLeftAlone()
    {
        const Document document(
            600, 300, {layer(1, 600, 300, red), placed(layer(2, 50, 50, blue), 500, 200)});
        const RgbaImage part =
            composite(document, {.left = 0, .top = 0, .right = 100, .bottom = 100});
        QCOMPARE(part.pixel(99, 99), red);
    }
};

QTEST_APPLESS_MAIN(CompositorTest)
#include "tst_compositor.moc"
