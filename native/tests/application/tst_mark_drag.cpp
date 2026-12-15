#include "application/mark_drag.h"

#include <QTest>

using namespace click::application;
using namespace click::domain;

namespace {

constexpr Rgba black {.r = 0, .g = 0, .b = 0, .a = 255};
constexpr Rgba white {.r = 255, .g = 255, .b = 255, .a = 255};

Document whiteSheet()
{
    return {20, 20, {{.id = 1, .name = "Layer", .pixels = TiledImage::filled(20, 20, white)}}};
}

ShapeMark line(Point end)
{
    return {.kind = ShapeKind::Line,
        .color = black,
        .width = 1,
        .start = {.x = 2.5, .y = 2.5},
        .end = end};
}

} // namespace

class MarkDragTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void eachMoveReplacesTheMarkInsteadOfAddingToIt()
    {
        PictureHistory history(whiteSheet());
        SequentialWorkers workers;
        MarkDrag drag(history, workers, line({.x = 2.5, .y = 2.5}));
        drag.update(line({.x = 17.5, .y = 2.5}));
        QCOMPARE(drag.preview().layers().front().pixels.pixel(15, 2), black);
        drag.update(line({.x = 2.5, .y = 17.5}));
        QCOMPARE(drag.preview().layers().front().pixels.pixel(15, 2), white);
        QCOMPARE(drag.preview().layers().front().pixels.pixel(2, 15), black);
        QVERIFY(!history.canUndo());
        QVERIFY(drag.finish());
        QVERIFY(history.canUndo());
        QCOMPARE(history.picture().layers().front().pixels.pixel(2, 15), black);
    }

    void aDragThatEndsWhereItStartedIsNoStep()
    {
        PictureHistory history(whiteSheet());
        SequentialWorkers workers;
        MarkDrag drag(history, workers, line({.x = 2.5, .y = 2.5}));
        QVERIFY(!drag.finish());
        QVERIFY(!history.canUndo());
    }

    void aHiddenLayerIsNotPainted()
    {
        Document picture = whiteSheet();
        Layer hidden = picture.layers().front();
        hidden.visible = false;
        PictureHistory history(picture.replacing(hidden));
        SequentialWorkers workers;
        MarkDrag drag(history, workers, line({.x = 9.5, .y = 9.5}));
        QVERIFY(!drag.paints());
        QVERIFY(!drag.finish());
    }

    void aGradientCoversTheWholePicture()
    {
        PictureHistory history(whiteSheet());
        SequentialWorkers workers;
        MarkDrag drag(history, workers,
            GradientMark {.from = black,
                .to = white,
                .start = {.x = 0, .y = 0},
                .end = {.x = 20, .y = 0},
                .area = {.left = 0, .top = 0, .right = 20, .bottom = 20}});
        QVERIFY(drag.finish());
        QCOMPARE(history.picture().layers().front().pixels.pixel(0, 19).r, std::uint8_t {6});
    }
};

QTEST_GUILESS_MAIN(MarkDragTest)
#include "tst_mark_drag.moc"
