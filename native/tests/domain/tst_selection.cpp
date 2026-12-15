#include "domain/selection.h"

#include <QTest>

#include <vector>

using namespace click::domain;

namespace {

constexpr Rgba white {.r = 255, .g = 255, .b = 255, .a = 255};
constexpr Rgba red {.r = 255, .g = 0, .b = 0, .a = 255};

RgbaImage filled(int width, int height, Rgba color)
{
    RgbaImage image(width, height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            image.setPixel(x, y, color);
        }
    }
    return image;
}

} // namespace

class SelectionTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void aRectangleHasHardEdgesAndStaysInThePicture()
    {
        const auto box =
            Selection::rectangle(10, 10, {.left = -2, .top = 3, .right = 4, .bottom = 20});
        QVERIFY(box.has_value());
        QCOMPARE(box->bounds(), (PixelRect {.left = 0, .top = 3, .right = 4, .bottom = 10}));
        QCOMPARE(box->at(3, 3), std::uint8_t {255});
        QCOMPARE(box->at(4, 3), std::uint8_t {0});
        QCOMPARE(Selection::rectangle(10, 10, {.left = 12, .top = 0, .right = 14, .bottom = 4})
                     .has_value(),
            false);
    }

    void anEllipseIsFullInsideAndSoftAtTheEdge()
    {
        const auto round =
            Selection::ellipse(40, 40, {.left = 0, .top = 0, .right = 40, .bottom = 40});
        QVERIFY(round.has_value());
        QCOMPARE(round->at(20, 20), std::uint8_t {255});
        QCOMPARE(round->at(0, 0), std::uint8_t {0});
        const std::uint8_t edge = round->at(5, 5);
        QVERIFY(edge > 0 && edge < 255);
    }

    void aLassoFillsItsPolygon()
    {
        const std::vector<Point> triangle {{.x = 0, .y = 0}, {.x = 20, .y = 0}, {.x = 0, .y = 20}};
        const auto lasso = Selection::polygon(20, 20, triangle);
        QVERIFY(lasso.has_value());
        QCOMPARE(lasso->at(2, 2), std::uint8_t {255});
        QCOMPARE(lasso->at(15, 15), std::uint8_t {0});
        QCOMPARE(lasso->at(9, 10), std::uint8_t {128});
        QCOMPARE(Selection::polygon(20, 20, std::vector<Point> {{}, {.x = 5, .y = 5}}).has_value(),
            false);
    }

    void selectionsAddUpAndCutEachOther()
    {
        const auto left =
            *Selection::rectangle(10, 10, {.left = 0, .top = 0, .right = 4, .bottom = 4});
        const auto right =
            *Selection::rectangle(10, 10, {.left = 6, .top = 6, .right = 10, .bottom = 10});
        const Selection both = left.united(right);
        QCOMPARE(both.at(1, 1), std::uint8_t {255});
        QCOMPARE(both.at(8, 8), std::uint8_t {255});
        QCOMPARE(both.at(5, 5), std::uint8_t {0});

        const auto cut = both.without(right);
        QVERIFY(cut.has_value());
        QCOMPARE(cut->bounds(), left.bounds());
        QCOMPARE(left.without(left).has_value(), false);
    }

    void invertingTakesTheRestOfThePicture()
    {
        const auto box =
            *Selection::rectangle(10, 10, {.left = 2, .top = 2, .right = 8, .bottom = 8});
        const auto rest = box.inverted();
        QVERIFY(rest.has_value());
        QCOMPARE(rest->at(0, 0), std::uint8_t {255});
        QCOMPARE(rest->at(5, 5), std::uint8_t {0});
        QCOMPARE(Selection::all(10, 10).inverted().has_value(), false);
    }

    void paintOutsideGoesBackToWhatWasThere()
    {
        const auto box =
            *Selection::rectangle(4, 1, {.left = 1, .top = 0, .right = 3, .bottom = 1});
        RgbaImage painted = filled(4, 1, red);
        box.keepInside(painted, filled(4, 1, white), 0, 0);
        QCOMPARE(painted.pixel(0, 0), white);
        QCOMPARE(painted.pixel(1, 0), red);
        QCOMPARE(painted.pixel(3, 0), white);
    }

    void aSoftEdgeMixesWithoutLeakingTheColorOfClearPixels()
    {
        const std::vector<Point> half {
            {.x = 0, .y = 0}, {.x = 0.5, .y = 0}, {.x = 0.5, .y = 1}, {.x = 0, .y = 1}};
        const auto soft = *Selection::polygon(1, 1, half);
        RgbaImage painted = filled(1, 1, red);
        soft.keepInside(painted, RgbaImage(1, 1), 0, 0);
        QCOMPARE(painted.pixel(0, 0), (Rgba {.r = 255, .g = 0, .b = 0, .a = 128}));
    }

    void theOutlineFollowsTheEdgeOfTheSelection()
    {
        const auto box =
            *Selection::rectangle(10, 10, {.left = 2, .top = 3, .right = 5, .bottom = 7});
        const auto segments = box.outline();
        QCOMPARE(segments.size(), std::size_t {4});
        QVERIFY(std::ranges::find(segments, Selection::Segment {{.x = 2, .y = 3}, {.x = 5, .y = 3}})
            != segments.end());
        QVERIFY(std::ranges::find(segments, Selection::Segment {{.x = 5, .y = 3}, {.x = 5, .y = 7}})
            != segments.end());
    }
};

QTEST_GUILESS_MAIN(SelectionTest)
#include "tst_selection.moc"
