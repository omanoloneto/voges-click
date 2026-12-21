#include "application/color_adjustment.h"

#include <QTest>

#include <memory>

using namespace click::application;
using namespace click::domain;

namespace {

constexpr Rgba red {.r = 255, .a = 129};
constexpr Rgba cyan {.g = 255, .b = 255, .a = 129};

} // namespace

class ColorAdjustmentTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void aShiftedLayerChangesOnlyInsideBothPictureAndSelection()
    {
        const PictureHistory history(Document(4, 4,
            {{.id = 1,
                .name = "Layer",
                .pixels = TiledImage::filled(8, 6, red),
                .offsetX = -2,
                .offsetY = 1}}));
        const auto selection = Selection::rectangle(4, 4, {.left = 1, .right = 4, .bottom = 3});
        const ColorAdjustment adjustment(history, std::make_shared<const Selection>(*selection));
        SequentialWorkers workers;
        const auto preview = adjustment.render(invertMatrix, workers);
        QVERIFY(preview.has_value());
        QCOMPARE(preview->pixels.pixel(2, 0), red);
        QCOMPARE(preview->pixels.pixel(3, 0), cyan);
        QCOMPARE(preview->pixels.pixel(5, 1), cyan);
        QCOMPARE(preview->pixels.pixel(6, 1), red);
        QCOMPARE(preview->pixels.pixel(5, 2), red);
        QVERIFY(!history.isDirty());
    }

    void aSoftSelectionEdgeMixesTheTwoColorsWithoutChangingAlpha()
    {
        const PictureHistory history(
            Document(7, 7, {{.id = 1, .name = "Layer", .pixels = TiledImage::filled(7, 7, red)}}));
        const auto ellipse = Selection::ellipse(7, 7, {.right = 7, .bottom = 7});
        const auto inside = std::make_shared<const Selection>(*ellipse);
        SequentialWorkers workers;
        const auto result = ColorAdjustment(history, inside).render(invertMatrix, workers);
        QVERIFY(result.has_value());
        bool foundSoftEdge = false;
        for (int y = 0; y < 7; ++y) {
            for (int x = 0; x < 7; ++x) {
                const auto weight = inside->at(x, y);
                foundSoftEdge = foundSoftEdge || (weight > 0 && weight < 255);
                const auto after = result->pixels.pixel(x, y);
                QCOMPARE(after.a, red.a);
                QCOMPARE(after.r, 255 - weight);
                QCOMPARE(after.g, weight);
            }
        }
        QVERIFY(foundSoftEdge);
    }

    void onlyChangedTilesCostAnUndoStep()
    {
        PictureHistory history(Document(
            512, 256, {{.id = 1, .name = "Layer", .pixels = TiledImage::filled(512, 256, red)}}));
        SequentialWorkers workers;
        const auto selection = Selection::rectangle(512, 256, {.right = 2, .bottom = 1});
        const ColorAdjustment adjustment(history, std::make_shared<const Selection>(*selection));
        const auto unchanged = adjustment.render(identityMatrix, workers);
        QVERIFY(unchanged.has_value());
        QVERIFY(!applyAdjustment(history, *unchanged));
        QVERIFY(!history.canUndo());
        const auto preview = adjustment.render(invertMatrix, workers);
        QVERIFY(preview.has_value());
        QVERIFY(applyAdjustment(history, *preview));
        const auto was = history.activeLayer().pixels;
        history.undo();
        QCOMPARE(history.activeLayer().pixels.pixel(0, 0), red);
        QCOMPARE(history.activeLayer().pixels.tiles()[1], was.tiles()[1]);
        history.redo();
        QCOMPARE(history.activeLayer().pixels.pixel(0, 0), cyan);
        QVERIFY(!history.canRedo());
    }

    void repeatedTilesRemainSharedWhenTheWholeLayerChanges()
    {
        const PictureHistory history(Document(
            512, 256, {{.id = 1, .name = "Layer", .pixels = TiledImage::filled(512, 256, red)}}));
        SequentialWorkers workers;
        const auto preview = ColorAdjustment(history, nullptr).render(invertMatrix, workers);
        QVERIFY(preview.has_value());
        const auto tiles = preview->pixels.tiles();
        QCOMPARE(tiles.size(), std::size_t {2});
        QCOMPARE(tiles.front(), tiles.back());
    }

    void aHiddenLayerIsNotAdjusted()
    {
        PictureHistory history(Document(8, 8,
            {{.id = 1,
                .name = "Layer",
                .pixels = TiledImage::filled(8, 8, red),
                .visible = false}}));
        SequentialWorkers workers;
        const auto preview = ColorAdjustment(history, nullptr).render(invertMatrix, workers);
        QVERIFY(preview.has_value());
        QVERIFY(!applyAdjustment(history, *preview));
        QVERIFY(!history.isDirty());
    }

    void cancellationDoesNotReturnAPartialLayer()
    {
        const PictureHistory history(Document(
            512, 256, {{.id = 1, .name = "Layer", .pixels = TiledImage::filled(512, 256, red)}}));
        SequentialWorkers workers;
        const auto result =
            ColorAdjustment(history, nullptr).render(invertMatrix, workers, [] { return true; });
        QVERIFY(!result.has_value());
        QCOMPARE(result.error(), AdjustmentFailure::Cancelled);
        QVERIFY(!history.isDirty());
    }
};

QTEST_GUILESS_MAIN(ColorAdjustmentTest)
#include "tst_color_adjustment.moc"
