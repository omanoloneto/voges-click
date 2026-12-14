#include "application/paint_stroke.h"
#include "domain/document_difference.h"

#include <QTest>

using namespace click::application;
using namespace click::domain;

namespace {

constexpr Rgba white {.r = 255, .g = 255, .b = 255, .a = 255};
constexpr Rgba black {.r = 0, .g = 0, .b = 0, .a = 255};
constexpr Pen pencil {.kind = PenKind::Pencil, .color = black, .width = 4, .hardness = 1};

Document paper(int width = 600, int height = 400)
{
    return {width, height,
        {{.id = 1, .name = "Paper", .pixels = TiledImage::filled(width, height, white)}}};
}

Rgba shown(const Document &picture, int x, int y)
{
    const Layer &layer = picture.layers().front();
    return layer.pixels.pixel(x - layer.offsetX, y - layer.offsetY);
}

} // namespace

class PaintStrokeTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void theStrokeShowsWhileItIsDrawnAndIsOneStepWhenFinished()
    {
        PictureHistory history(paper());
        SequentialWorkers workers;
        PaintStroke stroke(history, workers, pencil, {.x = 100, .y = 100});
        QVERIFY(stroke.paints());
        QVERIFY(stroke.started().has_value());
        static_cast<void>(stroke.moveTo({.x = 300, .y = 100}));
        QCOMPARE(shown(stroke.preview(), 200, 100), black);
        // até o fim do traço o histórico não muda
        QCOMPARE(shown(history.picture(), 200, 100), white);
        QVERIFY(!history.canUndo());

        stroke.finish();
        QVERIFY(history.canUndo());
        QCOMPARE(shown(history.picture(), 200, 100), black);
        history.undo();
        QCOMPARE(shown(history.picture(), 200, 100), white);
    }

    void thePressureOfThePenReachesThePaint()
    {
        PictureHistory history(paper());
        SequentialWorkers workers;
        const Pen brush {.kind = PenKind::Brush, .color = black, .width = 10, .hardness = 1};
        PaintStroke stroke(history, workers, brush, {.x = 100, .y = 100}, 0.5);
        static_cast<void>(stroke.moveTo({.x = 300, .y = 100}, 0.5));
        QCOMPARE(
            shown(stroke.preview(), 200, 100), (Rgba {.r = 127, .g = 127, .b = 127, .a = 255}));
    }

    void eachMoveSaysWhatChanged()
    {
        PictureHistory history(paper());
        SequentialWorkers workers;
        PaintStroke stroke(history, workers, pencil, {.x = 100, .y = 100});
        Document before = stroke.preview();
        const auto changed = stroke.moveTo({.x = 140, .y = 120});
        QVERIFY(changed.has_value());
        const auto difference = changedArea(before, stroke.preview());
        QVERIFY(difference.has_value());
        // os tiles que mudaram cobrem a área dita, e não mais que os tiles dela
        QVERIFY(difference->contains(*changed));
        QCOMPARE(stroke.moveTo({.x = 140, .y = 120}), std::nullopt);
    }

    void aHiddenLayerIsNotPainted()
    {
        Document picture = paper();
        Layer hidden = picture.layers().front();
        hidden.visible = false;
        PictureHistory history(picture.replacing(hidden));
        SequentialWorkers workers;
        PaintStroke stroke(history, workers, pencil, {.x = 100, .y = 100});
        QVERIFY(!stroke.paints());
        QCOMPARE(stroke.moveTo({.x = 200, .y = 100}), std::nullopt);
        stroke.finish();
        QVERIFY(!history.canUndo());
    }

    void aSmallLayerGrowsToCoverThePicture()
    {
        PictureHistory history(Document(
            600, 400, {{.id = 1, .name = "Small", .pixels = TiledImage::filled(50, 50, white)}}));
        SequentialWorkers workers;
        PaintStroke stroke(history, workers, pencil, {.x = 500, .y = 300});
        stroke.finish();
        const Layer &grown = history.picture().layers().front();
        QCOMPARE(grown.bounds(), (PixelRect {.left = 0, .top = 0, .right = 600, .bottom = 400}));
        QCOMPARE(shown(history.picture(), 500, 300), black);
        QCOMPARE(shown(history.picture(), 10, 10), white);
    }

    void paintStaysInsideThePicture()
    {
        PictureHistory history(paper(100, 100));
        SequentialWorkers workers;
        PaintStroke stroke(history, workers, pencil, {.x = -50, .y = 50});
        static_cast<void>(stroke.moveTo({.x = 50, .y = 50}));
        stroke.finish();
        const Layer &layer = history.picture().layers().front();
        QCOMPARE(layer.bounds(), (PixelRect {.left = 0, .top = 0, .right = 100, .bottom = 100}));
        QCOMPARE(shown(history.picture(), 0, 50), black);
    }

    void movingTheEraserOverPaintTakesItAway()
    {
        PictureHistory history(paper());
        SequentialWorkers workers;
        PaintStroke eraser(history, workers,
            {.kind = PenKind::Eraser, .color = black, .width = 20, .hardness = 1},
            {.x = 100, .y = 100});
        static_cast<void>(eraser.moveTo({.x = 200, .y = 100}));
        eraser.finish();
        QCOMPARE(shown(history.picture(), 150, 100).a, std::uint8_t {0});
        QCOMPARE(shown(history.picture(), 150, 200), white);
    }

    // Os pedaços de um movimento não dependem uns dos outros: em qualquer ordem, a mesma figura.
    void piecesPaintedInAnyOrderGiveTheSamePicture()
    {
        class Backwards final : public Workers {
        public:
            void run(std::size_t count, const std::function<void(std::size_t)> &task) override
            {
                for (std::size_t index = count; index > 0; --index) {
                    task(index - 1);
                }
            }
        };
        const Pen soft {.kind = PenKind::Brush, .color = black, .width = 300, .hardness = 0};
        PictureHistory inOrder(paper(900, 700));
        PictureHistory reversed(paper(900, 700));
        SequentialWorkers sequential;
        Backwards backwards;
        PaintStroke one(inOrder, sequential, soft, {.x = 100, .y = 200});
        PaintStroke other(reversed, backwards, soft, {.x = 100, .y = 200});
        for (const Point point : {Point {.x = 400, .y = 260}, Point {.x = 700, .y = 500}}) {
            QCOMPARE(one.moveTo(point), other.moveTo(point));
        }
        QVERIFY(one.preview().layers().front().pixels.toImage()
            == other.preview().layers().front().pixels.toImage());
    }
};

QTEST_APPLESS_MAIN(PaintStrokeTest)
#include "tst_paint_stroke.moc"
