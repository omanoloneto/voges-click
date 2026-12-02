#include "domain/flood_fill.h"

#include <QTest>

#include <algorithm>

using namespace click::domain;

namespace {

constexpr Rgba white {.r = 255, .g = 255, .b = 255, .a = 255};
constexpr Rgba black {.r = 0, .g = 0, .b = 0, .a = 255};

RgbaImage filled(int width, int height, Rgba color)
{
    RgbaImage image(width, height);
    image.fill(color);
    return image;
}

std::ptrdiff_t reached(const FillArea &area)
{
    return std::ranges::count(area.mask, std::uint8_t {1});
}

} // namespace

class FloodFillTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void fillsTheInsideOfAClosedOutlineAndNothingOutside()
    {
        RgbaImage image = filled(10, 10, white);
        for (int i = 2; i <= 7; ++i) {
            image.setPixel(i, 2, black);
            image.setPixel(i, 7, black);
            image.setPixel(2, i, black);
            image.setPixel(7, i, black);
        }

        const auto area = fillArea(image, 4, 4);

        QVERIFY(area.has_value());
        const auto at = [&](int x, int y) {
            return area->mask.at(static_cast<std::size_t>(y) * 10 + static_cast<std::size_t>(x));
        };
        QCOMPARE(at(3, 3), std::uint8_t {1});
        QCOMPARE(at(6, 6), std::uint8_t {1});
        QCOMPARE(at(2, 4), std::uint8_t {0}); // o contorno fica
        QCOMPARE(at(0, 0), std::uint8_t {0}); // fora é outra área
        QCOMPARE(reached(*area), std::ptrdiff_t {16});
        QCOMPARE(area->bounds, (PixelRect {.left = 3, .top = 3, .right = 7, .bottom = 7}));
    }

    void crossesASoftEdgeWithinTheToleranceButNotAHardOne()
    {
        RgbaImage image = filled(5, 1, white);
        image.setPixel(1, 0, {.r = 0xE0, .g = 0xE0, .b = 0xE0, .a = 255});
        image.setPixel(3, 0, {.r = 0x40, .g = 0x40, .b = 0x40, .a = 255});

        const auto area = fillArea(image, 0, 0);

        QVERIFY(area.has_value());
        QCOMPARE(area->mask, (std::vector<std::uint8_t> {1, 1, 1, 0, 0}));
    }

    void aDiagonalGapDoesNotLeakAsFillsGoFourWays()
    {
        RgbaImage image = filled(3, 3, white);
        image.setPixel(1, 0, black);
        image.setPixel(0, 1, black);

        const auto area = fillArea(image, 0, 0);

        QVERIFY(area.has_value());
        QCOMPARE(reached(*area), std::ptrdiff_t {1});
    }

    void transparentPixelsMatchWhateverColorTheyKeep()
    {
        RgbaImage image(3, 1);
        image.setPixel(1, 0, {.r = 255, .g = 0, .b = 0, .a = 0});

        const auto area = fillArea(image, 0, 0);

        QVERIFY(area.has_value());
        QCOMPARE(area->mask, (std::vector<std::uint8_t> {1, 1, 1}));
    }

    void thePatchIsTheBoxOfTheAreaTheColorOnItClearElsewhere()
    {
        RgbaImage image = filled(5, 4, white);
        image.setPixel(1, 1, black);
        image.setPixel(2, 1, black);
        image.setPixel(3, 1, black);
        image.setPixel(2, 2, black);
        const Rgba color {.r = 0xED, .g = 0x1C, .b = 0x24, .a = 255};

        const auto patch = fillPatch(image, 2, 1, color, 0);

        QVERIFY(patch.has_value());
        QCOMPARE(patch->left, 1);
        QCOMPARE(patch->top, 1);
        QCOMPARE(patch->pixels.width(), 3);
        QCOMPARE(patch->pixels.height(), 2);
        RgbaImage expected(3, 2);
        expected.setPixel(0, 0, color);
        expected.setPixel(1, 0, color);
        expected.setPixel(2, 0, color);
        expected.setPixel(1, 1, color);
        QVERIFY(patch->pixels == expected);
    }

    void outsideTheImageThereIsNothingToFill()
    {
        const RgbaImage image = filled(2, 2, white);
        QVERIFY(!fillArea(image, 2, 0).has_value());
        QVERIFY(!fillArea(image, -1, 0).has_value());
        QVERIFY(!fillPatch(image, 0, 2, black).has_value());
    }

    void aFillOfTheWholeLargePictureDoesNotOverflowTheStack()
    {
        const RgbaImage image = filled(2048, 2048, white);

        const auto area = fillArea(image, 1000, 1000);

        QVERIFY(area.has_value());
        QCOMPARE(reached(*area), std::ptrdiff_t {2048} * 2048);
    }
};

QTEST_APPLESS_MAIN(FloodFillTest)
#include "tst_flood_fill.moc"
