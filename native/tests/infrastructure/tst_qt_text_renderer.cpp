#include "domain/opaque_bounds.h"
#include "infrastructure/qt_text_renderer.h"

#include <QTest>

using namespace click::application;
using namespace click::domain;
using namespace click::infrastructure;

class QtTextRendererTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void writesTheTextInItsColorAndSize()
    {
        const auto image = QtTextRenderer().render(
            "Hello", {.size = 40, .bold = false, .color = {.r = 255, .g = 0, .b = 0, .a = 255}});
        QVERIFY(image.has_value());
        QVERIFY(image->height() >= 40);
        QVERIFY(image->width() > 40);
        bool red = false;
        for (int y = 0; y < image->height() && !red; ++y) {
            for (int x = 0; x < image->width() && !red; ++x) {
                const Rgba pixel = image->pixel(x, y);
                red = pixel == Rgba {.r = 255, .g = 0, .b = 0, .a = 255};
            }
        }
        QVERIFY(red);
    }

    void eachLineGoesBelowThePreviousOne()
    {
        const TextStyle style {.size = 30, .bold = false, .color = {.a = 255}};
        const auto one = QtTextRenderer().render("Line", style);
        const auto two = QtTextRenderer().render("Line\nLine", style);
        QVERIFY(one.has_value() && two.has_value());
        QVERIFY(two->height() > one->height() * 3 / 2);
    }

    void boldIsWider()
    {
        const auto regular =
            QtTextRenderer().render("Wide words", {.size = 40, .bold = false, .color = {.a = 255}});
        const auto bold =
            QtTextRenderer().render("Wide words", {.size = 40, .bold = true, .color = {.a = 255}});
        QVERIFY(regular.has_value() && bold.has_value());
        QVERIFY(bold->width() >= regular->width());
    }

    void onlySpacesGiveNothing()
    {
        QCOMPARE(
            QtTextRenderer().render("   ", {.size = 20, .color = {.a = 255}}).has_value(), false);
    }
};

QTEST_MAIN(QtTextRendererTest)
#include "tst_qt_text_renderer.moc"
