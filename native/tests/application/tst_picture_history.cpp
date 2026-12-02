#include "application/picture_history.h"
#include "domain/picture_limits.h"

#include <QTest>

using namespace click::application;
using namespace click::domain;

namespace {

constexpr int width = 40;
constexpr int height = 30;

// Uma figura de uma camada só, toda de um tom: cabe num tile.
Document picture(std::uint8_t shade)
{
    return {width, height,
        {Layer {.id = 1,
            .name = "Background",
            .pixels = TiledImage::filled(width, height, {.r = 0, .g = 0, .b = shade, .a = 255})}}};
}

std::uint8_t shadeOf(const PictureHistory &history)
{
    return history.picture().layers().front().pixels.pixel(0, 0).b;
}

int undoAll(PictureHistory &history)
{
    int steps = 0;
    for (; history.canUndo(); ++steps) {
        history.undo();
    }
    return steps;
}

} // namespace

class PictureHistoryTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void theHistoryKeepsTheStepsThatFitItsMemory()
    {
        PictureHistory history(picture(0), 3 * tileBytes);
        for (std::uint8_t shade = 1; shade < 6; ++shade) {
            history.commit(picture(shade));
        }

        QCOMPARE(history.undoBytes(), 3 * tileBytes);
        QCOMPARE(undoAll(history), 3);
        QCOMPARE(shadeOf(history), std::uint8_t {2});
    }

    void oneStepIsKeptEvenWhenItDoesNotFit()
    {
        PictureHistory history(picture(0), 0);
        for (std::uint8_t shade = 1; shade < 4; ++shade) {
            history.commit(picture(shade));
        }

        QCOMPARE(undoAll(history), 1);
        QCOMPARE(shadeOf(history), std::uint8_t {2});
    }

    void stepsThatShareThePixelsOfThePictureTakeNoMemory()
    {
        PictureHistory history(picture(0), 0);
        for (int step = 1; step <= 8; ++step) {
            Layer faded = history.activeLayer();
            faded.opacity = 1 - step / 10.0;
            history.commit(history.picture().replacing(faded));
        }

        QCOMPARE(history.undoBytes(), std::int64_t {0});
        QCOMPARE(undoAll(history), 8);
        QVERIFY(!history.isDirty());
    }

    void undoAndRedoWalkTheSteps()
    {
        PictureHistory history(picture(0));
        history.commit(picture(1));
        history.commit(picture(2));

        history.undo();
        QCOMPARE(shadeOf(history), std::uint8_t {1});
        QVERIFY(history.canRedo());
        history.redo();
        QCOMPARE(shadeOf(history), std::uint8_t {2});
        QVERIFY(!history.canRedo());
    }

    void aNewStepAfterAnUndoDropsWhatCouldBeRedone()
    {
        PictureHistory history(picture(0));
        history.commit(picture(1));
        history.undo();
        QVERIFY(!history.isDirty());
        QVERIFY(history.canRedo());

        history.commit(picture(2));

        QVERIFY(!history.canRedo());
        QCOMPARE(shadeOf(history), std::uint8_t {2});
        QCOMPARE(undoAll(history), 1);
        QCOMPARE(shadeOf(history), std::uint8_t {0});
    }

    void undoingAndRedoingWithNothingToDoChangesNothing()
    {
        PictureHistory history(picture(7));
        const std::uint64_t revision = history.revision();

        history.undo();
        history.redo();

        QCOMPARE(shadeOf(history), std::uint8_t {7});
        QCOMPARE(history.revision(), revision);
    }

    void commitsInARowWithTheSameKeyAreOneStep()
    {
        PictureHistory history(picture(0));
        history.commit(picture(1), "opacity");
        history.commit(picture(2), "opacity");
        history.commit(picture(3), "opacity");

        QCOMPARE(shadeOf(history), std::uint8_t {3});
        QCOMPARE(undoAll(history), 1);
        QCOMPARE(shadeOf(history), std::uint8_t {0});
    }

    void anotherKeyOrNoKeyStartsANewStep()
    {
        PictureHistory history(picture(0));
        history.commit(picture(1), "opacity");
        history.commit(picture(2), "hue");
        history.commit(picture(3));
        history.commit(picture(4));

        QCOMPARE(undoAll(history), 4);
    }

    void anUndoEndsTheRunOfMergedSteps()
    {
        PictureHistory history(picture(0));
        history.commit(picture(1), "opacity");
        history.commit(picture(2));
        history.undo();

        history.commit(picture(3), "opacity");

        QCOMPARE(undoAll(history), 2);
    }

    void savingMarksTheCleanPoint()
    {
        PictureHistory history(picture(0));
        QVERIFY(!history.isDirty());

        history.commit(picture(1));
        QVERIFY(history.isDirty());
        history.markSaved();
        QVERIFY(!history.isDirty());

        history.commit(picture(2));
        QVERIFY(history.isDirty());
        // desfazer até o ponto salvo deixa a figura limpa de novo
        history.undo();
        QVERIFY(!history.isDirty());
        history.undo();
        QVERIFY(history.isDirty());
    }

    void theRevisionGrowsWithEveryChange()
    {
        PictureHistory history(picture(0));
        const std::uint64_t start = history.revision();

        history.commit(picture(1));
        history.undo();
        history.redo();

        QCOMPARE(history.revision(), start + 3);
    }

    void theTopLayerStartsActiveAndNewIdsComeAfterTheHighest()
    {
        Document layered(width, height,
            {Layer {.id = 4, .name = "A", .pixels = TiledImage::transparent(width, height)},
                Layer {.id = 9, .name = "B", .pixels = TiledImage::transparent(width, height)},
                Layer {.id = 2, .name = "C", .pixels = TiledImage::transparent(width, height)}});
        PictureHistory history(std::move(layered));

        QCOMPARE(history.activeLayerId(), 2);
        QCOMPARE(history.activeLayerIndex(), std::size_t {2});
        QCOMPARE(history.newLayerId(), 10);
        QCOMPARE(history.newLayerId(), 11);
    }

    void onlyALayerOfThePictureCanBeMadeActive()
    {
        Document layered(width, height,
            {Layer {.id = 1, .name = "A", .pixels = TiledImage::transparent(width, height)},
                Layer {.id = 2, .name = "B", .pixels = TiledImage::transparent(width, height)}});
        PictureHistory history(std::move(layered));

        history.setActiveLayer(1);
        QCOMPARE(history.activeLayer().name, std::string("A"));
        history.setActiveLayer(77);
        QCOMPARE(history.activeLayerId(), 1);
    }

    void whenTheActiveLayerGoesAwayTheTopOneTakesItsPlace()
    {
        Document layered(width, height,
            {Layer {.id = 1, .name = "A", .pixels = TiledImage::transparent(width, height)},
                Layer {.id = 2, .name = "B", .pixels = TiledImage::transparent(width, height)}});
        PictureHistory history(std::move(layered));
        history.commit(
            history.picture().withLayers(
                {Layer {.id = 3, .name = "C", .pixels = TiledImage::transparent(width, height)}}),
            std::nullopt, 3);
        QCOMPARE(history.activeLayerId(), 3);

        history.undo();

        QCOMPARE(history.activeLayerId(), 2);
    }

    void replacingThePictureForgetsTheHistory()
    {
        PictureHistory history(picture(0));
        history.commit(picture(1));
        history.commit(picture(2));
        history.undo();

        history.replace(picture(9));

        QVERIFY(!history.canUndo());
        QVERIFY(!history.canRedo());
        QVERIFY(!history.isDirty());
        QCOMPARE(shadeOf(history), std::uint8_t {9});
        QCOMPARE(history.undoBytes(), std::int64_t {0});
    }
};

QTEST_APPLESS_MAIN(PictureHistoryTest)
#include "tst_picture_history.moc"
