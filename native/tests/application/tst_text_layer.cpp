#include "application/fake_text_renderer.h"
#include "application/text_layer.h"

#include <QTest>

using namespace click::application;
using namespace click::domain;

namespace {

constexpr Rgba red {.r = 255, .g = 0, .b = 0, .a = 255};

Document twoLayers()
{
    return {100, 100,
        {{.id = 1, .name = "A", .pixels = TiledImage::transparent(100, 100)},
            {.id = 2, .name = "B", .pixels = TiledImage::transparent(100, 100)}}};
}

} // namespace

class TextLayerTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void theTextGoesOnANewLayerAboveTheActiveOneAtTheClick()
    {
        PictureHistory history(twoLayers());
        history.setActiveLayer(1);
        const FakeTextRenderer renderer;
        QVERIFY(addTextLayer(history, renderer, "  Hi\n", {.x = 10.7, .y = 20.2},
            {.size = 12, .bold = true, .color = red}));
        QCOMPARE(renderer.asked, std::string("Hi"));
        QVERIFY(renderer.askedStyle.bold);
        const Layer &layer = history.activeLayer();
        QCOMPARE(history.activeLayerIndex(), std::size_t {1});
        QCOMPARE(layer.name, std::string("Hi"));
        QCOMPARE(layer.bounds(), (PixelRect {.left = 10, .top = 20, .right = 30, .bottom = 32}));
        QCOMPARE(layer.pixels.pixel(0, 0), red);
        QVERIFY(history.canUndo());
    }

    void anEmptyTextDoesNothing()
    {
        PictureHistory history(twoLayers());
        const FakeTextRenderer renderer;
        QVERIFY(!addTextLayer(history, renderer, " \n ", {}, {}));
        QVERIFY(!history.canUndo());
    }

    void theLayerIsNamedAfterTheFirstLineUpTo30Letters()
    {
        QCOMPARE(textLayerName("Title\nsecond line"), std::string("Title"));
        QCOMPARE(textLayerName(std::string(40, 'a')), std::string(30, 'a'));
        // letras de mais de um byte não são cortadas no meio
        std::string accents;
        for (int i = 0; i < 31; ++i) {
            accents += "é";
        }
        std::string thirty;
        for (int i = 0; i < 30; ++i) {
            thirty += "é";
        }
        QCOMPARE(textLayerName(accents), thirty);
    }
};

QTEST_GUILESS_MAIN(TextLayerTest)
#include "tst_text_layer.moc"
