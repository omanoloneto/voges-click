#include "domain/picture_limits.h"
#include "infrastructure/tga_reader.h"

#include <QFile>
#include <QTest>

#include <cstdint>
#include <vector>

using namespace click::application;
using namespace click::domain;
using namespace click::infrastructure;
using namespace Qt::StringLiterals;

namespace {

using Bytes = std::vector<std::uint8_t>;

Bytes fixture(const QString &name)
{
    QFile file(QString::fromUtf8(CLICK_FIXTURES_DIR "/images/") + name);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray data = file.readAll();
    return {data.begin(), data.end()};
}

Bytes bytesOf(const RgbaImage &image)
{
    return {image.bytes().begin(), image.bytes().end()};
}

// O cabeçalho de 18 bytes de um TGA de cores diretas sem RLE.
Bytes header(int width, int height, std::uint8_t bits, std::uint8_t descriptor)
{
    const auto wide = static_cast<unsigned>(width);
    const auto tall = static_cast<unsigned>(height);
    return {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, static_cast<std::uint8_t>(wide & 0xFFU),
        static_cast<std::uint8_t>(wide >> 8U), static_cast<std::uint8_t>(tall & 0xFFU),
        static_cast<std::uint8_t>(tall >> 8U), bits, descriptor};
}

} // namespace

class TgaTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void everyKindOpensWithItsPixels_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("pixels");
        QTest::newRow("true color") << u"picture.tga"_s << u"picture.rgba"_s;
        QTest::newRow("true color, RLE") << u"tga_rle.tga"_s << u"picture.rgba"_s;
        QTest::newRow("rows from the bottom") << u"tga_bottom_up.tga"_s << u"picture.rgba"_s;
        QTest::newRow("palette") << u"tga_palette.tga"_s << u"opaque.rgba"_s;
        QTest::newRow("palette, RLE") << u"tga_palette_rle.tga"_s << u"opaque.rgba"_s;
        QTest::newRow("gray") << u"tga_gray.tga"_s << u"gray.rgba"_s;
        QTest::newRow("gray, RLE") << u"tga_gray_rle.tga"_s << u"gray.rgba"_s;
    }

    void everyKindOpensWithItsPixels()
    {
        QFETCH(QString, file);
        QFETCH(QString, pixels);
        const auto read = readTga(fixture(file));
        QVERIFY(read.has_value());
        QCOMPARE(read->width(), 6);
        QCOMPARE(read->height(), 4);
        QVERIFY(bytesOf(*read) == fixture(pixels));
    }

    void sixteenBitsHaveFiveBitsPerColorAndOneForAlpha()
    {
        Bytes bytes = header(2, 1, 16, 0x21);
        // vermelho cheio e opaco; azul cheio com o bit de alfa apagado
        for (const std::uint16_t pixel : {std::uint16_t {0xFC00}, std::uint16_t {0x001F}}) {
            bytes.push_back(static_cast<std::uint8_t>(pixel & 0xFFU));
            bytes.push_back(static_cast<std::uint8_t>(pixel >> 8U));
        }
        const auto read = readTga(bytes);
        QVERIFY(read.has_value());
        QCOMPARE(read->pixel(0, 0), (Rgba {.r = 255, .g = 0, .b = 0, .a = 255}));
        QCOMPARE(read->pixel(1, 0), (Rgba {.r = 0, .g = 0, .b = 255, .a = 0}));
    }

    void withoutAlphaBitsThe32BitPixelsAreOpaque()
    {
        Bytes bytes = header(1, 1, 32, 0x20);
        bytes.insert(bytes.end(), {10, 20, 30, 0});
        QCOMPARE(readTga(bytes)->pixel(0, 0), (Rgba {.r = 30, .g = 20, .b = 10, .a = 255}));
    }

    void aFileCutShortIsRefused()
    {
        const Bytes whole = fixture(u"tga_rle.tga"_s);
        QVERIFY(!whole.empty());
        for (std::size_t length = 0; length + 1 < whole.size(); ++length) {
            const auto read = readTga(std::span(whole).first(length));
            QVERIFY2(!read.has_value(), qPrintable(QString::number(length)));
        }
    }

    void bytesOfOtherFormatsAreNotATga()
    {
        for (const QString &file : {u"picture.png"_s, u"picture.bmp"_s, u"picture.gif"_s,
                 u"turned.jpg"_s, u"picture.webp"_s, u"picture.tiff"_s}) {
            QCOMPARE(readTga(fixture(file)).error(), ReadFailure::NotAPicture);
        }
    }

    void aTgaLargerThanAllowedIsRefusedBeforeAnyPixel()
    {
        QCOMPARE(readTga(header(maxPictureSide + 1, 1, 24, 0)).error(), ReadFailure::TooLarge);
        QCOMPARE(readTga(header(1000, 1000, 24, 0), std::uint64_t {1000} * 1000 * 4).error(),
            ReadFailure::TooLarge);
    }
};

QTEST_APPLESS_MAIN(TgaTest)
#include "tst_tga.moc"
