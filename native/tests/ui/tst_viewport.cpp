#include "ui/viewport.h"

#include <QTest>

#include <cmath>

using namespace click::domain;
using namespace click::ui;

namespace {

bool near(Point a, Point b)
{
    return std::hypot(a.x - b.x, a.y - b.y) < 1e-9;
}

Viewport viewOf(int width, int height, double viewWidth = 1048, double viewHeight = 848)
{
    Viewport view;
    view.setView(viewWidth, viewHeight);
    view.setPicture(width, height);
    return view;
}

} // namespace

class ViewportTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void zoomStopsAtTheStepsOfVersion1()
    {
        QCOMPARE(Viewport::nextZoom(1, 1), std::optional {1.5});
        QCOMPARE(Viewport::nextZoom(1, -1), std::optional {0.75});
        QCOMPARE(Viewport::nextZoom(0.3, 1), std::optional {0.5});
        QCOMPARE(Viewport::nextZoom(32, 1), std::nullopt);
        QCOMPARE(Viewport::nextZoom(0.125, -1), std::nullopt);
        QCOMPARE(Viewport::clampZoom(100), 32.0);
        QCOMPARE(Viewport::clampZoom(0.001), 0.05);
    }

    void aNewPictureFitsWithTheMarginAround()
    {
        // 1000 × 800 de espaço depois da margem de 24 px
        const Viewport view = viewOf(2000, 800);
        QCOMPARE(view.zoom(), 0.5);
        QVERIFY(near(view.origin(), {.x = 24, .y = 224}));
        QVERIFY(near(view.toPicture({.x = 524, .y = 424}), {.x = 1000, .y = 400}));
    }

    void fitFollowsTheViewUntilAnExplicitZoomEvenAtTheSameScale()
    {
        Viewport view;
        view.setPicture(1000, 800);
        view.setView(1048, 848);
        QCOMPARE(view.zoom(), 1.0);
        view.zoomAt(1, {.x = 524, .y = 424});
        view.setView(548, 448);
        QCOMPARE(view.zoom(), 1.0);
        view.fit();
        QCOMPARE(view.zoom(), 0.5);
        view.setView(1048, 848);
        QCOMPARE(view.zoom(), 1.0);
    }

    void zoomingKeepsThePointUnderTheCursor()
    {
        Viewport view = viewOf(4000, 4000);
        const Point cursor {.x = 300, .y = 200};
        const Point under = view.toPicture(cursor);
        view.zoomAt(2, cursor);
        QCOMPARE(view.zoom(), 2.0);
        QVERIFY(near(view.toPicture(cursor), under));
    }

    void aPictureThatFitsStaysInTheMiddle()
    {
        Viewport view = viewOf(100, 50);
        view.zoomAt(1, {.x = 0, .y = 0});
        view.panBy({.x = 300, .y = 300});
        QVERIFY(near(view.origin(), {.x = 474, .y = 399}));
    }

    void panningStopsWithTheMarginShowing()
    {
        Viewport view = viewOf(4000, 4000);
        view.zoomAt(1, {.x = 0, .y = 0});
        view.panBy({.x = 10'000, .y = 10'000});
        QVERIFY(near(view.origin(), {.x = 24, .y = 24}));
        view.panBy({.x = -100'000, .y = -100'000});
        QVERIFY(near(view.origin(), {.x = 1048 - 4000 - 24, .y = 848 - 4000 - 24}));
    }

    void onlyThePartOnTheScreenIsVisible()
    {
        Viewport view = viewOf(4000, 4000);
        view.zoomAt(1, {.x = 0, .y = 0});
        view.panBy({.x = -1000, .y = -500});
        const Rect visible = view.visiblePicture();
        QVERIFY(near(view.toPicture({}), {.x = visible.left, .y = visible.top}));
        QCOMPARE(visible.width(), 1048.0);
        QCOMPARE(visible.height(), 848.0);
    }

    void resizingTheViewKeepsItsMiddleOnTheSamePlace()
    {
        Viewport view = viewOf(4000, 4000);
        view.zoomAt(2, {.x = 524, .y = 424});
        const Point middle = view.toPicture({.x = 524, .y = 424});
        view.setView(1448, 1048);
        QVERIFY(near(view.toPicture({.x = 724, .y = 524}), middle));
    }
};

QTEST_APPLESS_MAIN(ViewportTest)
#include "tst_viewport.moc"
