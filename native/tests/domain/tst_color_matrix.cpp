#include "domain/color_matrix.h"

#include <QTest>

#include <cmath>

using namespace click::domain;

class ColorMatrixTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void noAdjustmentLeavesTheColorsAlone() { verifyClose(adjustmentMatrix({}), identityMatrix); }

    void invertingTwiceGivesTheImageBack()
    {
        verifyClose(combine(invertMatrix, invertMatrix), identityMatrix);
    }

    void aFullTurnOfHueChangesNothing() { verifyClose(hueMatrix(360), identityMatrix); }

    void noSaturationGivesTheSameGrayOnTheThreeChannels()
    {
        const ColorMatrix gray = saturationMatrix(-1);
        for (std::size_t column = 0; column < 5; ++column) {
            QCOMPARE(gray.at(column), gray.at(5 + column));
            QCOMPARE(gray.at(column), gray.at(10 + column));
        }
        QVERIFY(std::abs(gray[0] + gray[1] + gray[2] - 1) < 1e-6);
    }

    void brightnessMovesTheThreeChannelsAndKeepsTheAlpha()
    {
        const ColorMatrix brighter = brightnessMatrix(0.5);
        QVERIFY(brighter[4] > 0);
        QCOMPARE(brighter[15], 0.0);
        QCOMPARE(brighter[18], 1.0);
        QCOMPARE(brighter[19], 0.0);
    }

    void applyingTheIdentityKeepsTheColor()
    {
        const Rgba color {.r = 12, .g = 200, .b = 77, .a = 130};
        QCOMPARE(applyColorMatrix(identityMatrix, color), color);
    }

    void applyingInvertFlipsTheChannelsAndKeepsTheAlpha()
    {
        QCOMPARE(applyColorMatrix(invertMatrix, {.r = 0, .g = 255, .b = 100, .a = 130}),
            (Rgba {.r = 255, .g = 0, .b = 155, .a = 130}));
    }

    void appliedValuesStayBetween0And255()
    {
        const Rgba light =
            applyColorMatrix(brightnessMatrix(1), {.r = 200, .g = 10, .b = 0, .a = 255});
        QCOMPARE(light, (Rgba {.r = 255, .g = 255, .b = 255, .a = 255}));
        const Rgba dark =
            applyColorMatrix(brightnessMatrix(-1), {.r = 200, .g = 10, .b = 0, .a = 255});
        QCOMPARE(dark, (Rgba {.r = 0, .g = 0, .b = 0, .a = 255}));
    }

    void adjustingATileLeavesTransparentAndOutOfBoundsColorsIntact()
    {
        const Rgba color {.r = 9, .g = 210, .b = 67, .a = 128};
        const Rgba invisible {.r = 231, .a = 0};
        RgbaImage tile(3, 1);
        tile.fill(color);
        tile.setPixel(0, 0, invisible);
        adjustColors(tile, {.right = 2, .bottom = 1}, invertMatrix);
        QCOMPARE(tile.pixel(0, 0), invisible);
        QCOMPARE(tile.pixel(1, 0), applyColorMatrix(invertMatrix, color));
        QCOMPARE(tile.pixel(2, 0), color);
    }

    void grayscaleOfAGrayIsTheSameGray()
    {
        const Rgba gray {.r = 128, .g = 128, .b = 128, .a = 255};
        QCOMPARE(applyColorMatrix(saturationMatrix(-1), gray), gray);
    }

private:
    static void verifyClose(const ColorMatrix &actual, const ColorMatrix &expected)
    {
        for (std::size_t i = 0; i < expected.size(); ++i) {
            QVERIFY2(std::abs(actual.at(i) - expected.at(i)) < 1e-6,
                qPrintable(QStringLiteral("entry %1").arg(i)));
        }
    }
};

QTEST_APPLESS_MAIN(ColorMatrixTest)
#include "tst_color_matrix.moc"
