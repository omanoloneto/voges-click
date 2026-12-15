#include "application/floating_piece.h"

#include <QTest>

#include <numbers>

using namespace click::application;
using namespace click::domain;

namespace {

constexpr Rgba white {.r = 255, .g = 255, .b = 255, .a = 255};
constexpr Rgba red {.r = 255, .g = 0, .b = 0, .a = 255};

// Uma folha branca de 20 × 20 e, por cima, um quadrado vermelho de 4 × 4 em (2, 2).
Document picture()
{
    return {20, 20,
        {{.id = 1, .name = "Back", .pixels = TiledImage::filled(20, 20, white)},
            {.id = 2,
                .name = "Square",
                .pixels = TiledImage::filled(4, 4, red),
                .offsetX = 2,
                .offsetY = 2}}};
}

Rgba shownAtLayer(const Document &picture, int x, int y)
{
    const Layer &layer = picture.layers().back();
    const PixelRect bounds = layer.bounds();
    if (x < bounds.left || y < bounds.top || x >= bounds.right || y >= bounds.bottom) {
        return {};
    }
    return layer.pixels.pixel(x - bounds.left, y - bounds.top);
}

} // namespace

class FloatingPieceTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void theWholeLayerIsLiftedAndMoved()
    {
        PictureHistory history(picture());
        SequentialWorkers workers;
        auto floating = FloatingPiece::lift(history, nullptr);
        QVERIFY(floating.has_value());
        QCOMPARE(
            floating->transform().box(), (Rect {.left = 2, .top = 2, .right = 6, .bottom = 6}));
        floating->transform().moveBy({.x = 10, .y = 5});
        QVERIFY(floating->apply(history, workers));
        QCOMPARE(shownAtLayer(history.picture(), 12, 7), red);
        QCOMPARE(shownAtLayer(history.picture(), 3, 3), Rgba {});
    }

    void onlyTheSelectionIsLiftedAndTheRestStays()
    {
        PictureHistory history(picture());
        history.setActiveLayer(1);
        SequentialWorkers workers;
        const Selection left =
            *Selection::rectangle(20, 20, {.left = 0, .top = 0, .right = 10, .bottom = 20});
        auto floating = FloatingPiece::lift(history, &left);
        QVERIFY(floating.has_value());
        floating->transform().moveBy({.x = 10, .y = 0});
        QVERIFY(floating->apply(history, workers));
        const Layer &back = history.picture().layers().front();
        QCOMPARE(back.pixels.pixel(15, 5), white);
        QCOMPARE(back.pixels.pixel(5, 5), Rgba {});
    }

    void stretchingGrowsAroundTheMiddleWithSoftEdges()
    {
        PictureHistory history(picture());
        SequentialWorkers workers;
        auto floating = FloatingPiece::lift(history, nullptr);
        QVERIFY(floating.has_value());
        // dobrado na largura, em volta do meio da caixa
        floating->transform() = FreeTransform(floating->transform().box(),
            {.center = {.x = 4, .y = 4}, .scaleX = 2, .scaleY = 1, .angle = 0});
        QVERIFY(floating->apply(history, workers));
        QCOMPARE(shownAtLayer(history.picture(), 1, 3), red);
        QCOMPARE(shownAtLayer(history.picture(), 6, 3), red);
        // a borda esticada mistura com o transparente de fora
        const std::uint8_t edge = shownAtLayer(history.picture(), 0, 3).a;
        QVERIFY(edge > 0 && edge < 255);
        QCOMPARE(shownAtLayer(history.picture(), 4, 7), Rgba {});
    }

    void anUntouchedBoxIsNoStepAndAChangedPictureDropsIt()
    {
        PictureHistory history(picture());
        SequentialWorkers workers;
        auto floating = FloatingPiece::lift(history, nullptr);
        QVERIFY(floating.has_value());
        QVERIFY(!floating->apply(history, workers));
        floating->transform().moveBy({.x = 1, .y = 0});
        history.setActiveLayer(1);
        QVERIFY(!floating->fits(history));
        QVERIFY(!floating->apply(history, workers));
    }

    void nothingIsLiftedFromAHiddenOrEmptyLayer()
    {
        Document hidden = picture();
        Layer square = hidden.layers().back();
        square.visible = false;
        QCOMPARE(FloatingPiece::lift(PictureHistory(hidden.replacing(square)), nullptr).has_value(),
            false);
        const Document empty(
            4, 4, {{.id = 1, .name = "Empty", .pixels = TiledImage::transparent(4, 4)}});
        QCOMPARE(FloatingPiece::lift(PictureHistory(empty), nullptr).has_value(), false);
    }
};

QTEST_GUILESS_MAIN(FloatingPieceTest)
#include "tst_floating_piece.moc"
