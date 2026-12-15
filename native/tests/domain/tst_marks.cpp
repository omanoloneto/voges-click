#include "domain/marks.h"

#include <QTest>

using namespace click::domain;

namespace {

constexpr Rgba black {.r = 0, .g = 0, .b = 0, .a = 255};
constexpr Rgba white {.r = 255, .g = 255, .b = 255, .a = 255};

RgbaImage sheet(int width, int height)
{
    RgbaImage image(width, height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            image.setPixel(x, y, white);
        }
    }
    return image;
}

RgbaImage painted(const ShapeMark &shape, int side = 20)
{
    RgbaImage image = sheet(side, side);
    shape.paint(image, 0, 0, {.left = 0, .top = 0, .right = side, .bottom = side});
    return image;
}

} // namespace

class MarksTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void aLineCoversItsWidthWithRoundEnds()
    {
        const RgbaImage image = painted({.kind = ShapeKind::Line,
            .color = black,
            .width = 3,
            .start = {.x = 4.5, .y = 10.5},
            .end = {.x = 15.5, .y = 10.5}});
        QCOMPARE(image.pixel(10, 10), black);
        QCOMPARE(image.pixel(10, 11), black);
        QCOMPARE(image.pixel(10, 13), white);
        // a ponta redonda passa do fim, mas não do raio
        QCOMPARE(image.pixel(16, 10), black);
        QCOMPARE(image.pixel(18, 10), white);
    }

    void aRectangleIsAnOutlineWithSquareCornersOrFilled()
    {
        ShapeMark rectangle {.kind = ShapeKind::Rectangle,
            .color = black,
            .width = 1,
            .start = {.x = 4.5, .y = 4.5},
            .end = {.x = 14.5, .y = 12.5}};
        const RgbaImage outline = painted(rectangle);
        QCOMPARE(outline.pixel(4, 4), black);
        QCOMPARE(outline.pixel(14, 12), black);
        QCOMPARE(outline.pixel(9, 4), black);
        QCOMPARE(outline.pixel(9, 8), white);
        QCOMPARE(outline.pixel(3, 4), white);

        rectangle.filled = true;
        rectangle.start = {.x = 4, .y = 4};
        rectangle.end = {.x = 14, .y = 12};
        const RgbaImage filled = painted(rectangle);
        QCOMPARE(filled.pixel(9, 8), black);
        QCOMPARE(filled.pixel(4, 4), black);
        QCOMPARE(filled.pixel(14, 8), white);
    }

    void anEllipseTouchesItsBoxOnlyInTheMiddleOfEachSide()
    {
        const RgbaImage image = painted({.kind = ShapeKind::Ellipse,
            .color = black,
            .width = 1,
            .start = {.x = 2.5, .y = 2.5},
            .end = {.x = 16.5, .y = 16.5}});
        QCOMPARE(image.pixel(9, 2), black);
        QCOMPARE(image.pixel(2, 9), black);
        QCOMPARE(image.pixel(2, 2), white);
        QCOMPARE(image.pixel(9, 9), white);
    }

    void theStrengthOfTheColorIsItsAlpha()
    {
        const RgbaImage image = painted({.kind = ShapeKind::Rectangle,
            .color = {.r = 0, .g = 0, .b = 0, .a = 128},
            .filled = true,
            .start = {.x = 0, .y = 0},
            .end = {.x = 20, .y = 20}});
        QCOMPARE(image.pixel(10, 10).r, std::uint8_t {127});
    }

    void anEmptyShapePaintsNothing()
    {
        const RgbaImage image = painted({.kind = ShapeKind::Line,
            .color = black,
            .width = 9,
            .start = {.x = 10, .y = 10},
            .end = {.x = 10, .y = 10}});
        QCOMPARE(image.pixel(10, 10), white);
    }

    void aGradientGoesFromOneColorToTheOtherAndStaysBeyondTheEnds()
    {
        RgbaImage image(100, 1);
        const GradientMark gradient {.from = black,
            .to = white,
            .start = {.x = 25, .y = 0},
            .end = {.x = 75, .y = 0},
            .area = {.left = 0, .top = 0, .right = 100, .bottom = 1}};
        gradient.paint(image, 0, 0, gradient.area);
        QCOMPARE(image.pixel(0, 0), black);
        QCOMPARE(image.pixel(99, 0), white);
        QCOMPARE(image.pixel(49, 0).r, std::uint8_t {125});
        QCOMPARE(image.pixel(49, 0).a, std::uint8_t {255});
    }

    void aGradientOnlyPaintsInsideItsArea()
    {
        RgbaImage image(4, 1);
        const GradientMark gradient {.from = black,
            .to = black,
            .start = {.x = 0, .y = 0},
            .end = {.x = 4, .y = 0},
            .area = {.left = 0, .top = 0, .right = 2, .bottom = 1}};
        gradient.paint(image, 0, 0, {.left = 0, .top = 0, .right = 4, .bottom = 1});
        QCOMPARE(image.pixel(1, 0), black);
        QCOMPARE(image.pixel(2, 0), (Rgba {}));
    }

    void pointsSnapToWherePixelsAreWhole()
    {
        QCOMPARE(snapped({.x = 3.2, .y = 7.9}, 1), (Point {.x = 3.5, .y = 7.5}));
        QCOMPARE(snapped({.x = 3.2, .y = 7.9}, 2), (Point {.x = 3, .y = 8}));
    }

    void shiftKeepsLinesAt45DegreesAndBoxesSquare()
    {
        const Point line = constrained({.x = 0, .y = 0}, {.x = 10, .y = 1}, ShapeKind::Line);
        QVERIFY(std::abs(line.y) < 1e-9);
        QVERIFY(std::abs(line.x - std::hypot(10, 1)) < 1e-9);
        QCOMPARE(constrained({.x = 0, .y = 0}, {.x = -3, .y = 7}, ShapeKind::Rectangle),
            (Point {.x = -7, .y = 7}));
    }
};

QTEST_GUILESS_MAIN(MarksTest)
#include "tst_marks.moc"
