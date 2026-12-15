#include "domain/document_difference.h"

#include <QTest>

using namespace click::domain;

namespace {

constexpr Rgba white {.r = 255, .g = 255, .b = 255, .a = 255};
constexpr Rgba red {.r = 255, .g = 0, .b = 0, .a = 255};

Layer layer(int id, int width, int height)
{
    return {.id = id, .name = "Layer", .pixels = TiledImage::filled(width, height, white)};
}

Layer dotted(Layer layer, int x, int y)
{
    RgbaImage dot(1, 1);
    dot.setPixel(0, 0, red);
    layer.pixels = layer.pixels.patched(dot, x, y);
    return layer;
}

} // namespace

class DocumentDifferenceTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void theSamePictureChangesNothing()
    {
        const Document picture(600, 400, {layer(1, 600, 400)});
        QCOMPARE(changedArea(picture, picture), std::nullopt);
    }

    void aPaintedDotChangesOnlyItsTile()
    {
        const Document before(600, 400, {layer(1, 600, 400)});
        const Document after = before.replacing(dotted(before.layers()[0], 300, 10));
        QCOMPARE(changedArea(before, after),
            (std::optional<PixelRect>({.left = 256, .top = 0, .right = 512, .bottom = 256})));
    }

    void aMovedLayerChangesWhereItWasAndWhereItIs()
    {
        const Document before(600, 400, {layer(1, 600, 400), layer(2, 50, 50)});
        Layer moved = before.layers()[1];
        moved.offsetX = 100;
        const Document after = before.replacing(moved);
        QCOMPARE(changedArea(before, after),
            (std::optional<PixelRect>({.left = 0, .top = 0, .right = 150, .bottom = 50})));
    }

    void opacityChangesTheWholeLayer()
    {
        const Document before(600, 400, {layer(1, 600, 400), layer(2, 50, 50)});
        Layer faded = before.layers()[1];
        faded.opacity = 0.5;
        QCOMPARE(changedArea(before, before.replacing(faded)),
            (std::optional<PixelRect>({.left = 0, .top = 0, .right = 50, .bottom = 50})));
    }

    void pixelsOfAHiddenLayerDoNotShow()
    {
        Layer hidden = layer(2, 600, 400);
        hidden.visible = false;
        const Document before(600, 400, {layer(1, 600, 400), hidden});
        QCOMPARE(changedArea(before, before.replacing(dotted(hidden, 5, 5))), std::nullopt);
    }

    void addingRemovingAndReorderingLayersChangeWhereTheyAre()
    {
        const Document one(600, 400, {layer(1, 600, 400)});
        const Document two = one.withLayers({one.layers()[0], layer(2, 50, 60)});
        const std::optional<PixelRect> wholePicture(
            {.left = 0, .top = 0, .right = 600, .bottom = 400});
        QCOMPARE(changedArea(two, one),
            (std::optional<PixelRect>({.left = 0, .top = 0, .right = 50, .bottom = 60})));
        QCOMPARE(
            changedArea(two, two.withLayers({two.layers()[1], two.layers()[0]})), wholePicture);
    }

    void whatChangesOutsideThePictureDoesNotCount()
    {
        Layer wide = layer(1, 900, 400);
        wide.offsetX = -300;
        const Document before(600, 400, {wide});
        const Document after = before.replacing(dotted(wide, 10, 10));
        QCOMPARE(changedArea(before, after), std::nullopt);
    }
};

QTEST_APPLESS_MAIN(DocumentDifferenceTest)
#include "tst_document_difference.moc"
