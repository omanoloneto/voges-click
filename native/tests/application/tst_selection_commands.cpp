#include "application/fill.h"
#include "application/mark_drag.h"
#include "application/paint_stroke.h"
#include "application/selection_commands.h"

#include <QTest>

using namespace click::application;
using namespace click::domain;

namespace {

constexpr Rgba white {.r = 255, .g = 255, .b = 255, .a = 255};
constexpr Rgba red {.r = 255, .g = 0, .b = 0, .a = 255};
constexpr Rgba black {.r = 0, .g = 0, .b = 0, .a = 255};

Document whiteSheet()
{
    return {20, 20, {{.id = 1, .name = "Layer", .pixels = TiledImage::filled(20, 20, white)}}};
}

Selection leftHalf()
{
    return *Selection::rectangle(20, 20, {.left = 0, .top = 0, .right = 10, .bottom = 20});
}

Rgba pixelOf(const PictureHistory &history, int x, int y)
{
    return history.picture().layers().front().pixels.pixel(x, y);
}

} // namespace

class SelectionCommandsTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void fillingCoversOnlyTheSelection()
    {
        PictureHistory history(whiteSheet());
        SequentialWorkers workers;
        const Selection inside = leftHalf();
        QVERIFY(fillSelected(history, workers, red, &inside));
        QCOMPARE(pixelOf(history, 9, 19), red);
        QCOMPARE(pixelOf(history, 10, 0), white);
    }

    void withoutASelectionTheWholeLayerIsFilled()
    {
        PictureHistory history(whiteSheet());
        SequentialWorkers workers;
        QVERIFY(fillSelected(history, workers, red, nullptr));
        QCOMPARE(pixelOf(history, 19, 19), red);
    }

    void deletingClearsTheSelection()
    {
        PictureHistory history(whiteSheet());
        SequentialWorkers workers;
        QVERIFY(clearSelected(history, workers, leftHalf()));
        QCOMPARE(pixelOf(history, 0, 0), (Rgba {}));
        QCOMPARE(pixelOf(history, 15, 0), white);
        QVERIFY(history.canUndo());
    }

    void aHiddenLayerIsLeftAlone()
    {
        Document picture = whiteSheet();
        Layer hidden = picture.layers().front();
        hidden.visible = false;
        PictureHistory history(picture.replacing(hidden));
        SequentialWorkers workers;
        QVERIFY(!fillSelected(history, workers, red, nullptr));
        QVERIFY(!history.canUndo());
    }

    void aStrokeOnlyPaintsInsideTheSelection()
    {
        PictureHistory history(whiteSheet());
        SequentialWorkers workers;
        const Selection inside = leftHalf();
        PaintStroke stroke(history, workers,
            {.kind = PenKind::Pencil, .color = black, .width = 2, .hardness = 1}, {.x = 2, .y = 10},
            1, &inside);
        stroke.moveTo({.x = 18, .y = 10});
        stroke.finish();
        QCOMPARE(pixelOf(history, 5, 10), black);
        QCOMPARE(pixelOf(history, 15, 10), white);
    }

    void aShapeOnlyPaintsInsideTheSelection()
    {
        PictureHistory history(whiteSheet());
        SequentialWorkers workers;
        const Selection inside = leftHalf();
        MarkDrag drag(history, workers,
            ShapeMark {.kind = ShapeKind::Rectangle,
                .color = black,
                .filled = true,
                .start = {.x = 0, .y = 0},
                .end = {.x = 20, .y = 20}},
            &inside);
        QVERIFY(drag.finish());
        QCOMPARE(pixelOf(history, 5, 5), black);
        QCOMPARE(pixelOf(history, 15, 5), white);
    }

    void theBucketOnlyPaintsInsideAndNotFromAClickOutside()
    {
        const Document picture = whiteSheet();
        const Selection inside = leftHalf();
        const Layer &layer = picture.layers().front();
        QCOMPARE(filledLayer(picture, layer, 15, 5, red, 1, 32, &inside), std::nullopt);
        const auto filled = filledLayer(picture, layer, 5, 5, red, 1, 32, &inside);
        QVERIFY(filled.has_value());
        QCOMPARE(filled->pixels.pixel(9, 19), red);
        QCOMPARE(filled->pixels.pixel(10, 0), white);
    }
    void aCopyIsTheSelectedPartAndClearOutside()
    {
        const PictureHistory history(whiteSheet());
        const auto round =
            *Selection::ellipse(20, 20, {.left = 0, .top = 0, .right = 10, .bottom = 10});
        const Piece piece = selectedPiece(history, &round);
        QCOMPARE(piece.left, 0);
        QCOMPARE(piece.pixels.width(), 10);
        QCOMPARE(piece.pixels.pixel(5, 5), white);
        QCOMPARE(piece.pixels.pixel(0, 0).a, std::uint8_t {0});
        QCOMPARE(selectedPiece(history, nullptr).pixels.width(), 20);
    }

    void aPasteGoesOnANewLayerAboveTheActive()
    {
        PictureHistory history(whiteSheet());
        RgbaImage dot(2, 2);
        dot.setPixel(0, 0, red);
        QVERIFY(pasteAsLayer(history, {.pixels = dot, .left = 4, .top = 6}, "Pasted"));
        QCOMPARE(history.picture().layers().size(), std::size_t {2});
        QCOMPARE(history.activeLayer().name, std::string("Pasted"));
        QCOMPARE(history.activeLayer().bounds(),
            (PixelRect {.left = 4, .top = 6, .right = 6, .bottom = 8}));
    }

    void ctrlJWithoutASelectionCopiesTheLayer()
    {
        PictureHistory history(whiteSheet());
        QVERIFY(layerFromSelection(history, nullptr, "unused"));
        QCOMPARE(history.activeLayer().name, std::string("Layer"));
        const Selection inside = leftHalf();
        QVERIFY(layerFromSelection(history, &inside, "Piece"));
        QCOMPARE(history.activeLayer().bounds(), inside.bounds());
    }

    void croppingKeepsWhatIsOutsideInTheLayers()
    {
        PictureHistory history(whiteSheet());
        QVERIFY(cropTo(history, {.left = 5, .top = 5, .right = 15, .bottom = 25}));
        QCOMPARE(history.picture().width(), 10);
        QCOMPARE(history.picture().height(), 15);
        QCOMPARE(history.activeLayer().offsetX, -5);
        QCOMPARE(history.activeLayer().pixels.width(), 20);
        QVERIFY(!cropTo(history, {.left = 0, .top = 0, .right = 10, .bottom = 15}));
        QVERIFY(!cropTo(history, {.left = 40, .top = 40, .right = 50, .bottom = 50}));
    }
};

QTEST_GUILESS_MAIN(SelectionCommandsTest)
#include "tst_selection_commands.moc"
