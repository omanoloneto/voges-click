#include "domain/blending.h"
#include "domain/color.h"

#include <QFile>
#include <QTest>

#include <array>
#include <cstdlib>
#include <span>
#include <vector>

using namespace click::domain;

namespace {

constexpr Rgba clear {};
constexpr Rgba red {.r = 255, .g = 0, .b = 0, .a = 255};
constexpr Rgba blue {.r = 0, .g = 0, .b = 255, .a = 255};

// A grade da referência: 16 cores de fundo por 16 cores de camada.
constexpr qsizetype gridBytes = qsizetype {16} * 16 * 4;
constexpr std::array referenceOpacities {1.0, 0.6, 0.25};

Rgba blend(BlendMode mode, double opacity, Rgba source, Rgba backdrop)
{
    const std::array<std::uint8_t, 4> over {source.r, source.g, source.b, source.a};
    std::array<std::uint8_t, 4> under {backdrop.r, backdrop.g, backdrop.b, backdrop.a};
    blendRow(mode, opacity, over, under);
    return {.r = under[0], .g = under[1], .b = under[2], .a = under[3]};
}

Rgba faded(Rgba color, std::uint8_t alpha)
{
    color.a = alpha;
    return color;
}

QByteArray reference()
{
    QFile file(QString::fromUtf8(CLICK_FIXTURES_DIR "/blend_reference.rgba"));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

std::span<const std::uint8_t> bytesOf(const QByteArray &data, qsizetype from, qsizetype count)
{
    const QByteArrayView view = QByteArrayView(data).sliced(from, count);
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): QByteArray guarda char
    return {reinterpret_cast<const std::uint8_t *>(view.data()), static_cast<std::size_t>(count)};
}

} // namespace

class BlendingTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // Cada modo, sobre fundo opaco, mostra o que o 1.2 mostra, a um passo por canal.
    // No modo normal o Skia faz a conta em 8 bits e chega a errar dois passos
    // (189 onde a conta exata dá 190,75); aqui fica o valor exato.
    void everyModeShowsWhatVersion1Shows()
    {
        const QByteArray data = reference();
        const qsizetype pictures = static_cast<qsizetype>(blendModes.size())
            * static_cast<qsizetype>(referenceOpacities.size());
        QCOMPARE(data.size(), gridBytes * (2 + pictures));
        const auto backdrop = bytesOf(data, 0, gridBytes);
        const auto source = bytesOf(data, gridBytes, gridBytes);

        qsizetype at = 2 * gridBytes;
        for (const BlendMode mode : blendModes) {
            const int tolerance = mode == BlendMode::Normal ? 2 : 1;
            for (const double opacity : referenceOpacities) {
                std::vector<std::uint8_t> shown(backdrop.begin(), backdrop.end());
                blendRow(mode, opacity, source, shown);

                const auto expected = bytesOf(data, at, gridBytes);
                for (std::size_t byte = 0; byte < shown.size(); ++byte) {
                    if (std::abs(shown[byte] - expected[byte]) > tolerance) {
                        QFAIL(qPrintable(
                            QStringLiteral("mode %1, opacity %2, pixel %3, channel %4: %5, not %6")
                                .arg(static_cast<int>(mode))
                                .arg(opacity)
                                .arg(byte / 4)
                                .arg(byte % 4)
                                .arg(shown[byte])
                                .arg(expected[byte])));
                    }
                }
                at += gridBytes;
            }
        }
    }

    void aSeeThroughLayerLeavesWhatIsUnderItInEveryMode()
    {
        const Rgba under {.r = 10, .g = 200, .b = 90, .a = 77};
        for (const BlendMode mode : blendModes) {
            QCOMPARE(blend(mode, 1, faded(red, 0), under), under);
            QCOMPARE(blend(mode, 0, red, under), under);
        }
    }

    void overNothingEveryModeShowsTheLayerAsItIs()
    {
        const Rgba over {.r = 10, .g = 200, .b = 90, .a = 255};
        for (const BlendMode mode : blendModes) {
            QCOMPARE(blend(mode, 1, over, clear), over);
        }
    }

    void opacityFadesTheLayer()
    {
        QCOMPARE(blend(BlendMode::Normal, 0.5, red, clear), faded(red, 128));
        QCOMPARE(blend(BlendMode::Multiply, 0.5, red, clear), faded(red, 128));
        QCOMPARE(blend(BlendMode::Normal, 0.5, red, blue),
            (Rgba {.r = 128, .g = 0, .b = 127, .a = 255}));
    }

    void normalKeepsTheColorOfAFaintLayerExactly()
    {
        const Rgba faint {.r = 201, .g = 33, .b = 7, .a = 3};
        QCOMPARE(blend(BlendMode::Normal, 1, faint, clear), faint);
    }

    void normalWeighsTwoSeeThroughLayersByTheirAlpha()
    {
        QCOMPARE(blend(BlendMode::Normal, 1, faded(red, 128), faded(blue, 128)),
            (Rgba {.r = 170, .g = 0, .b = 85, .a = 192}));
    }

    void aModeOnlyMixesWhereTheBackdropPaints()
    {
        const Rgba gray {.r = 128, .g = 128, .b = 128, .a = 128};
        // metade do vermelho fica como é, metade multiplica o cinza
        QCOMPARE(
            blend(BlendMode::Multiply, 1, red, gray), (Rgba {.r = 191, .g = 0, .b = 0, .a = 255}));
        QCOMPARE(blend(BlendMode::Screen, 1, faded(red, 128), faded(blue, 128)),
            (Rgba {.r = 170, .g = 0, .b = 170, .a = 192}));
    }

    void linearDodgeAddsColorAndAlphaAndStopsAtTheTop()
    {
        const Rgba under {.r = 100, .g = 100, .b = 100, .a = 255};
        QCOMPARE(blend(BlendMode::LinearDodge, 1, red, under),
            (Rgba {.r = 255, .g = 100, .b = 100, .a = 255}));
        QCOMPARE(blend(BlendMode::LinearDodge, 1, faded(red, 64), faded(under, 64)),
            (Rgba {.r = 178, .g = 50, .b = 50, .a = 128}));
        QCOMPARE(blend(BlendMode::LinearDodge, 1, faded(red, 128), faded(under, 200)),
            (Rgba {.r = 206, .g = 78, .b = 78, .a = 255}));
    }

    void aRowIsMixedPixelByPixel()
    {
        const std::array<std::uint8_t, 12> source {255, 0, 0, 255, 0, 0, 0, 0, 0, 0, 255, 255};
        std::array<std::uint8_t, 12> shown {9, 9, 9, 255, 9, 9, 9, 255, 9, 9, 9, 255};
        blendRow(BlendMode::Normal, 1, source, shown);
        QCOMPARE(
            shown, (std::array<std::uint8_t, 12> {255, 0, 0, 255, 9, 9, 9, 255, 0, 0, 255, 255}));
    }
};

QTEST_APPLESS_MAIN(BlendingTest)
#include "tst_blending.moc"
