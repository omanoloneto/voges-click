#include "domain/opaque_bounds.h"

#include <QTest>

using namespace click::domain;

class OpaqueBoundsTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void findsTheBoxAroundWhatIsNotTransparent()
    {
        RgbaImage image(8, 6);
        image.setPixel(2, 1, {.a = 1});
        image.setPixel(5, 3, {.a = 1});
        image.setPixel(3, 4, {.a = 1});

        QCOMPARE(opaqueBounds(image),
            std::optional(PixelRect {.left = 2, .top = 1, .right = 6, .bottom = 5}));
    }

    void anEmptyImageHasNoBox() { QCOMPARE(opaqueBounds(RgbaImage(4, 4)), std::nullopt); }

    void aFullImageIsItsOwnBox()
    {
        RgbaImage image(3, 2);
        image.fill({.a = 255});
        QCOMPARE(opaqueBounds(image),
            std::optional(PixelRect {.left = 0, .top = 0, .right = 3, .bottom = 2}));
    }
};

QTEST_APPLESS_MAIN(OpaqueBoundsTest)
#include "tst_opaque_bounds.moc"
