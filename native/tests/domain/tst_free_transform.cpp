#include "domain/free_transform.h"

#include <QTest>

#include <cmath>
#include <numbers>

using namespace click::domain;

namespace {

constexpr double pi = std::numbers::pi;
constexpr Rect startBox {.left = 10, .top = 10, .right = 30, .bottom = 20};

FreeTransform box()
{
    return FreeTransform(startBox);
}

void dragBox(FreeTransform &transform, Point from, Point to, DragOptions options = {})
{
    transform.startDrag(from, 2);
    transform.drag(to, options);
    transform.endDrag();
}

bool near(double value, double expected)
{
    return std::abs(value - expected) <= 1e-9;
}

bool near(Point point, Point expected)
{
    return std::hypot(point.x - expected.x, point.y - expected.y) <= 1e-9;
}

} // namespace

class FreeTransformTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void aClickGrabsAHandleTheInsideOrTheOutsideOfTheBox()
    {
        const FreeTransform transform = box();
        QCOMPARE(transform.gripAt({.x = 20, .y = 15}, 2).kind, GripKind::Move);
        QCOMPARE(transform.gripAt({.x = 50, .y = 15}, 2).kind, GripKind::Rotate);
        const TransformGrip corner = transform.gripAt({.x = 31, .y = 21}, 2);
        QCOMPARE(corner.kind, GripKind::Scale);
        QCOMPARE(corner.handle, TransformHandle::BottomRight);
        QCOMPARE(transform.gripAt({.x = 20, .y = 9}, 2).handle, TransformHandle::Top);
        // um quadradinho não toma o meio de uma caixa pequena
        QCOMPARE(transform.gripAt({.x = 20, .y = 14}, 8).kind, GripKind::Move);
        QCOMPARE(transform.gripAt({.x = 20, .y = 4}, 8).handle, TransformHandle::Top);
    }

    void movingLandsOnWholePixelsAndCanKeepToOneAxis()
    {
        FreeTransform transform = box();
        dragBox(transform, {.x = 20, .y = 15}, {.x = 25.4, .y = 12.6});
        QCOMPARE(transform.placement().center, (Point {.x = 25, .y = 13}));
        QVERIFY(transform.keepsPixels());
        QVERIFY(!transform.isIdentity());

        dragBox(transform, {.x = 25, .y = 13}, {.x = 45, .y = 16}, {.constrain = true});
        QCOMPARE(transform.placement().center, (Point {.x = 45, .y = 13}));
    }

    void aCornerKeepsTheProportionsUnlessToldOtherwise()
    {
        FreeTransform transform = box();
        dragBox(transform, {.x = 30, .y = 20}, {.x = 50, .y = 20});
        QCOMPARE(transform.placement().scaleX, 2.0);
        QCOMPARE(transform.placement().scaleY, 2.0);
        QVERIFY(near(transform.pointOf(TransformHandle::TopLeft), {.x = 10, .y = 10}));
        QCOMPARE(transform.width(), 40.0);
        QCOMPARE(transform.height(), 20.0);

        FreeTransform free = box();
        dragBox(free, {.x = 30, .y = 20}, {.x = 50, .y = 20}, {.constrain = true});
        QCOMPARE(free.placement().scaleX, 2.0);
        QCOMPARE(free.placement().scaleY, 1.0);
    }

    void aSideStretchesOneWayAndPastTheOtherSideItFlips()
    {
        FreeTransform transform = box();
        dragBox(transform, {.x = 30, .y = 15}, {.x = 40, .y = 15});
        QCOMPARE(transform.placement().scaleX, 1.5);
        QCOMPARE(transform.placement().scaleY, 1.0);
        QVERIFY(near(transform.pointOf(TransformHandle::Left), {.x = 10, .y = 15}));

        dragBox(transform, {.x = 40, .y = 15}, {.x = 0, .y = 15});
        QCOMPARE(transform.placement().scaleX, -0.5);
        QCOMPARE(transform.width(), 10.0);
        QVERIFY(near(transform.bounds().left, 0));
    }

    void scalingFromTheMiddleLeavesTheMiddleWhereItWas()
    {
        FreeTransform transform = box();
        dragBox(transform, {.x = 30, .y = 15}, {.x = 40, .y = 15}, {.fromCenter = true});
        QCOMPARE(transform.placement().scaleX, 2.0);
        QVERIFY(near(transform.placement().center, {.x = 20, .y = 15}));
    }

    void aBoxNeverGetsThinnerThanOnePixel()
    {
        FreeTransform transform = box();
        dragBox(transform, {.x = 30, .y = 15}, {.x = 10, .y = 15});
        QVERIFY(near(transform.width(), 1));
    }

    void turningFollowsThePointerAndCanGoInStepsOf15Degrees()
    {
        FreeTransform transform = box();
        dragBox(transform, {.x = 50, .y = 15}, {.x = 20, .y = 45});
        QVERIFY(near(transform.placement().angle, pi / 2));
        QVERIFY(!transform.keepsPixels());
        QVERIFY(near(transform.pointOf(TransformHandle::TopLeft), {.x = 25, .y = 5}));
        const Rect bounds = transform.bounds();
        QVERIFY(near(bounds.left, 15));
        QVERIFY(near(bounds.top, 5));
        QVERIFY(near(bounds.right, 25));
        QVERIFY(near(bounds.bottom, 25));

        FreeTransform stepped = box();
        dragBox(stepped, {.x = 50, .y = 15}, {.x = 50, .y = 22}, {.constrain = true});
        QVERIFY(near(stepped.placement().angle, FreeTransform::rotationStep));
    }

    void aTurnedBoxStillScalesAlongItsOwnSides()
    {
        FreeTransform transform(startBox, {.center = startBox.center(), .angle = pi / 2});
        const Point right = transform.pointOf(TransformHandle::Right);
        QVERIFY(near(right, {.x = 20, .y = 25}));
        dragBox(transform, right, {.x = 20, .y = 35});
        QVERIFY(near(transform.placement().scaleX, 1.5));
        QCOMPARE(transform.placement().scaleY, 1.0);
        QVERIFY(near(transform.pointOf(TransformHandle::Left), {.x = 20, .y = 5}));
    }

    void theMatricesPutPixelsWhereTheBoxSaysTheyAre()
    {
        const FreeTransform transform(
            startBox, {.center = {.x = 40, .y = 30}, .scaleX = 2, .scaleY = 0.5, .angle = 0.7});
        for (const Point local : {Point {}, Point {.x = 20, .y = 10}, Point {.x = 7, .y = 3}}) {
            QVERIFY(near(transform.matrix().map(local), transform.toImage(local)));
            QVERIFY(near(
                transform.imageMatrix().map(local + startBox.topLeft()), transform.toImage(local)));
        }
    }

    void aDragThatNeverStartedDoesNothing()
    {
        FreeTransform transform = box();
        transform.drag({.x = 90, .y = 90});
        QVERIFY(transform.isIdentity());
        QVERIFY(!transform.isDragging());
    }

    void nudgingMovesTheBoxWithoutTouchingItsPixels()
    {
        FreeTransform transform = box();
        transform.moveBy({.x = 3, .y = -2});
        QCOMPARE(transform.placement().center, (Point {.x = 23, .y = 13}));
        QVERIFY(transform.keepsPixels());
    }
};

QTEST_APPLESS_MAIN(FreeTransformTest)
#include "tst_free_transform.moc"
