#include "domain/document.h"

#include <QTest>

using namespace click::domain;

namespace {

Layer layer(int id, int width = 40, int height = 30)
{
    return {.id = id, .name = "Layer", .pixels = TiledImage::transparent(width, height)};
}

} // namespace

class DocumentTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void thereAre17BlendModesStartingWithNormal()
    {
        QCOMPARE(blendModes.size(), std::size_t {17});
        QCOMPARE(blendModes.front(), BlendMode::Normal);
        QCOMPARE(blendModes.back(), BlendMode::Luminosity);
    }

    void aLayerSitsWhereItsOffsetSays()
    {
        Layer moved = layer(1, 100, 50);
        moved.offsetX = -20;
        moved.offsetY = 10;
        QCOMPARE(moved.bounds(), (PixelRect {.left = -20, .top = 10, .right = 80, .bottom = 60}));
    }

    void onePlainLayerIsNotLayered() { QVERIFY(!Document(40, 30, {layer(1)}).isLayered()); }

    void anythingAFlatFileWouldLoseIsLayered()
    {
        QVERIFY(Document(40, 30, {layer(1), layer(2)}).isLayered());

        Layer faded = layer(1);
        faded.opacity = 0.5;
        QVERIFY(Document(40, 30, {faded}).isLayered());

        Layer blended = layer(1);
        blended.blend = BlendMode::Multiply;
        QVERIFY(Document(40, 30, {blended}).isLayered());

        Layer hidden = layer(1);
        hidden.visible = false;
        QVERIFY(Document(40, 30, {hidden}).isLayered());
    }

    void replacingSwapsTheLayerOfTheSameIdAndKeepsTheOthers()
    {
        const Document before(40, 30, {layer(1), layer(2), layer(3)});
        Layer renamed = before.layers()[1];
        renamed.name = "Sky";

        const Document after = before.replacing(renamed);

        QCOMPARE(after.layers().size(), std::size_t {3});
        QCOMPARE(after.layers()[0].name, std::string("Layer"));
        QCOMPARE(after.layers()[1].name, std::string("Sky"));
        QCOMPARE(after.layers()[2].name, std::string("Layer"));
        // o de antes nunca muda
        QCOMPARE(before.layers()[1].name, std::string("Layer"));
        QCOMPARE(after.width(), 40);
        QCOMPARE(after.height(), 30);
    }

    void replacingALayerThatIsNotThereChangesNothing()
    {
        const Document before(40, 30, {layer(1)});
        Layer stranger = layer(9);
        stranger.name = "Stranger";

        const Document after = before.replacing(stranger);

        QCOMPARE(after.layers().size(), std::size_t {1});
        QCOMPARE(after.layers()[0].id, 1);
    }
};

QTEST_APPLESS_MAIN(DocumentTest)
#include "tst_document.moc"
