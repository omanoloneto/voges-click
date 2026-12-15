#include "application/layer_commands.h"

#include <QTest>

#include <string>
#include <vector>

using namespace click::application;
using namespace click::domain;

namespace {

constexpr Rgba white {.r = 255, .g = 255, .b = 255, .a = 255};

// Três camadas, de baixo para cima A (1), B (2), C (3); a ativa é a de cima.
Document threeLayers()
{
    return {4, 4,
        {{.id = 1, .name = "A", .pixels = TiledImage::filled(4, 4, white)},
            {.id = 2, .name = "B", .pixels = TiledImage::transparent(4, 4)},
            {.id = 3, .name = "C", .pixels = TiledImage::transparent(4, 4)}}};
}

std::vector<std::string> namesOf(const PictureHistory &history)
{
    std::vector<std::string> names;
    for (const Layer &layer : history.picture().layers()) {
        names.push_back(layer.name);
    }
    return names;
}

using Names = std::vector<std::string>;

} // namespace

class LayerCommandsTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void aNewLayerGoesAboveTheActiveOneAndBecomesActive()
    {
        PictureHistory history(threeLayers());
        history.setActiveLayer(1);
        QVERIFY(addLayer(history, "Layer 1"));
        QCOMPARE(namesOf(history), (Names {"A", "Layer 1", "B", "C"}));
        QCOMPARE(history.activeLayer().name, std::string("Layer 1"));
        QCOMPARE(history.activeLayer().id, 4);
        QVERIFY(history.canUndo());
    }

    void aDuplicateHasTheSamePixelsAndANewId()
    {
        PictureHistory history(threeLayers());
        history.setActiveLayer(1);
        QVERIFY(duplicateLayer(history));
        QCOMPARE(namesOf(history), (Names {"A", "A", "B", "C"}));
        QCOMPARE(history.activeLayerIndex(), std::size_t {1});
        QVERIFY(history.activeLayer().id != 1);
        QCOMPARE(history.activeLayer().pixels.tiles(),
            history.picture().layers().front().pixels.tiles());
    }

    void deletingMakesTheLayerBelowActiveAndKeepsTheLastOne()
    {
        PictureHistory history(threeLayers());
        history.setActiveLayer(2);
        QVERIFY(deleteLayer(history));
        QCOMPARE(namesOf(history), (Names {"A", "C"}));
        QCOMPARE(history.activeLayer().name, std::string("A"));

        QVERIFY(deleteLayer(history));
        QVERIFY(!deleteLayer(history));
        QCOMPARE(namesOf(history), (Names {"C"}));
    }

    void mergingDownJoinsTheActiveLayerWithTheOneBelow()
    {
        PictureHistory history(threeLayers());
        QVERIFY(mergeDown(history));
        QCOMPARE(namesOf(history), (Names {"A", "B"}));
        QCOMPARE(history.activeLayer().name, std::string("B"));

        history.setActiveLayer(1);
        QVERIFY(!mergeDown(history));
        history.undo();
        QCOMPARE(namesOf(history), (Names {"A", "B", "C"}));
    }

    void flatteningOnlyChangesALayeredPicture()
    {
        PictureHistory history(threeLayers());
        QVERIFY(flatten(history));
        QCOMPARE(namesOf(history), (Names {"A"}));
        QVERIFY(!flatten(history));
    }

    void layersMoveUpAndDownTheStack()
    {
        PictureHistory history(threeLayers());
        history.setActiveLayer(1);
        QVERIFY(moveActiveLayer(history, 1));
        QCOMPARE(namesOf(history), (Names {"B", "A", "C"}));
        QVERIFY(moveActiveLayerToTop(history));
        QCOMPARE(namesOf(history), (Names {"B", "C", "A"}));
        QVERIFY(!moveActiveLayer(history, 1));
        QVERIFY(moveActiveLayerToBottom(history));
        QCOMPARE(namesOf(history), (Names {"A", "B", "C"}));
        QVERIFY(moveLayer(history, 2, 0));
        QCOMPARE(namesOf(history), (Names {"C", "A", "B"}));
        QVERIFY(!moveLayer(history, 0, 3));
    }

    void anotherLayerCanBeMadeActiveWithoutAStep()
    {
        PictureHistory history(threeLayers());
        QVERIFY(activateLayerBy(history, -1));
        QCOMPARE(history.activeLayer().name, std::string("B"));
        QVERIFY(!activateLayerBy(history, 2));
        QVERIFY(!history.canUndo());
    }

    void aNameLosesTheSpacesAtItsEndsAndAnEmptyOneIsIgnored()
    {
        PictureHistory history(threeLayers());
        QVERIFY(renameLayer(history, 2, "  Sky "));
        QCOMPARE(namesOf(history), (Names {"A", "Sky", "C"}));
        QVERIFY(!renameLayer(history, 2, "   "));
        QVERIFY(!renameLayer(history, 2, "Sky"));
        QVERIFY(!renameLayer(history, 42, "Sea"));
    }

    void visibilityChangesOnlyWhenItIsDifferent()
    {
        PictureHistory history(threeLayers());
        QVERIFY(!setLayerVisible(history, 2, true));
        QVERIFY(setLayerVisible(history, 2, false));
        QVERIFY(!history.picture().layers()[1].visible);
        QVERIFY(toggleActiveLayerVisible(history));
        QVERIFY(!history.activeLayer().visible);
    }

    void theTicksOfTheOpacitySliderAreOneStep()
    {
        PictureHistory history(threeLayers());
        QVERIFY(setActiveLayerOpacity(history, 0.8));
        QVERIFY(setActiveLayerOpacity(history, 0.5));
        QVERIFY(!setActiveLayerOpacity(history, 0.5));
        QCOMPARE(history.activeLayer().opacity, 0.5);
        history.undo();
        QCOMPARE(history.activeLayer().opacity, 1.0);
        QVERIFY(!history.canUndo());
    }

    void theLayerMovesByWholePixels()
    {
        PictureHistory history(threeLayers());
        QVERIFY(!moveActiveLayerBy(history, 0, 0));
        QCOMPARE(withActiveLayerMoved(history, 3, -2).layers().back().offsetX, 3);
        QVERIFY(!history.canUndo());
        QVERIFY(moveActiveLayerBy(history, 3, -2));
        QCOMPARE(history.activeLayer().offsetX, 3);
        QCOMPARE(history.activeLayer().offsetY, -2);
        QVERIFY(history.canUndo());
    }

    void theBlendModeIsAStep()
    {
        PictureHistory history(threeLayers());
        QVERIFY(!setActiveLayerBlend(history, BlendMode::Normal));
        QVERIFY(setActiveLayerBlend(history, BlendMode::Screen));
        QCOMPARE(history.activeLayer().blend, BlendMode::Screen);
        QVERIFY(history.canUndo());
    }
};

QTEST_GUILESS_MAIN(LayerCommandsTest)
#include "tst_layer_commands.moc"
