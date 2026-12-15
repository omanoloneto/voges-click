#include "domain/compositor.h"
#include "domain/layer_merge.h"

#include <QTest>

#include <vector>

using namespace click::domain;

namespace {

constexpr Rgba white {.r = 255, .g = 255, .b = 255, .a = 255};
constexpr Rgba red {.r = 255, .g = 0, .b = 0, .a = 255};
constexpr Rgba seeThroughBlue {.r = 0, .g = 0, .b = 255, .a = 128};

std::vector<std::uint8_t> bytesOf(const RgbaImage &image)
{
    return {image.bytes().begin(), image.bytes().end()};
}

} // namespace

class LayerMergeTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void aMergedLayerLooksAsTheTwoDid()
    {
        const Layer lower {.id = 1,
            .name = "Lower",
            .pixels = TiledImage::filled(6, 5, seeThroughBlue),
            .offsetX = 1,
            .opacity = 0.8};
        const Layer upper {.id = 2,
            .name = "Upper",
            .pixels = TiledImage::filled(4, 4, red),
            .offsetX = 3,
            .offsetY = 2,
            .opacity = 0.6,
            .blend = BlendMode::Multiply};
        const Document picture(8, 8, {lower, upper});

        const Layer merged = mergedDown(picture, lower, upper);

        QCOMPARE(merged.id, 1);
        QCOMPARE(merged.name, std::string("Lower"));
        QCOMPARE(merged.opacity, 1.0);
        QCOMPARE(merged.bounds(), (PixelRect {.left = 1, .top = 0, .right = 7, .bottom = 6}));
        QCOMPARE(bytesOf(flattened(picture.withLayers({merged}))), bytesOf(flattened(picture)));
    }

    void aHiddenLowerLayerGoesAway()
    {
        const Layer lower {
            .id = 1, .name = "Lower", .pixels = TiledImage::filled(2, 2, white), .visible = false};
        const Layer upper {.id = 2, .name = "Upper", .pixels = TiledImage::filled(1, 1, red)};
        const Layer merged = mergedDown(Document(2, 2, {lower, upper}), lower, upper);

        QVERIFY(merged.visible);
        QCOMPARE(merged.pixels.pixel(0, 0), red);
        QCOMPARE(merged.pixels.pixel(1, 1), (Rgba {}));
    }

    void aHiddenUpperLayerLeavesTheLowerAsItWas()
    {
        const Layer lower {.id = 1, .name = "Lower", .pixels = TiledImage::filled(2, 2, white)};
        const Layer upper {
            .id = 2, .name = "Upper", .pixels = TiledImage::filled(2, 2, red), .visible = false};
        const Layer merged = mergedDown(Document(2, 2, {lower, upper}), lower, upper);

        QCOMPARE(merged.pixels.pixel(1, 1), white);
        QCOMPARE(merged.pixels.tiles(), lower.pixels.tiles());
    }

    void flatteningKeepsTheBottomLayerAndWhatThePictureShows()
    {
        const Document picture(3, 3,
            {{.id = 4, .name = "Bottom", .pixels = TiledImage::filled(3, 3, white)},
                {.id = 9,
                    .name = "Top",
                    .pixels = TiledImage::filled(2, 2, seeThroughBlue),
                    .blend = BlendMode::Screen}});

        const Document flat = flattenedDocument(picture);

        QCOMPARE(flat.layers().size(), std::size_t {1});
        QCOMPARE(flat.layers().front().id, 4);
        QCOMPARE(flat.layers().front().name, std::string("Bottom"));
        QVERIFY(!flat.isLayered());
        QCOMPARE(bytesOf(flattened(flat)), bytesOf(flattened(picture)));
    }
};

QTEST_GUILESS_MAIN(LayerMergeTest)
#include "tst_layer_merge.moc"
