#include "domain/picture_limits.h"
#include "infrastructure/packbits.h"
#include "infrastructure/psd_reader.h"
#include "infrastructure/psd_writer.h"

#include <QFile>
#include <QTest>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

using namespace click::application;
using namespace click::domain;
using namespace click::infrastructure;
using namespace Qt::StringLiterals;

namespace {

using Bytes = std::vector<std::uint8_t>;

constexpr Rgba clear {};
// "Ação ✓" em UTF-8, escrito em bytes para não depender da página de código do compilador
constexpr std::string_view accentedName = "A\xC3\xA7\xC3\xA3o \xE2\x9C\x93";

Bytes fixture(const char *name)
{
    QFile file(QString::fromUtf8(CLICK_FIXTURES_DIR "/psd/") + QString::fromUtf8(name));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray data = file.readAll();
    return {data.begin(), data.end()};
}

Rgba rgba(std::uint32_t argb)
{
    return {.r = static_cast<std::uint8_t>(argb >> 16U),
        .g = static_cast<std::uint8_t>(argb >> 8U),
        .b = static_cast<std::uint8_t>(argb),
        .a = static_cast<std::uint8_t>(argb >> 24U)};
}

template <typename ColorAt>
RgbaImage filled(int width, int height, ColorAt colorAt)
{
    RgbaImage image(width, height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            image.setPixel(x, y, rgba(colorAt(x, y)));
        }
    }
    return image;
}

Layer plain(int id, std::string name, const RgbaImage &image)
{
    return {.id = id, .name = std::move(name), .pixels = TiledImage::fromImage(image)};
}

// As figuras de test/psd_test.dart do 1.x, que written_by_1x_test.dart salvou.
Document sample()
{
    const RgbaImage background = filled(40, 30, [](int x, int y) {
        return 0xFF000040U | (static_cast<std::uint32_t>(x) * 6 << 16U)
            | (static_cast<std::uint32_t>(y) * 8 << 8U);
    });
    const RgbaImage dot = filled(
        10, 10, [](int x, int y) { return x >= 2 && x < 8 && y >= 3 && y < 9 ? 0x80FF0000U : 0U; });
    Layer accented = plain(2, std::string(accentedName), dot);
    accented.offsetX = 25;
    accented.offsetY = -4;
    accented.opacity = 128 / 255.0;
    accented.blend = BlendMode::Multiply;
    accented.visible = false;
    return {40, 30, {plain(1, "Background", background), accented}};
}

Document withEmptyLayer()
{
    const RgbaImage paper = filled(8, 8, [](int, int) { return 0xFFFFFFFFU; });
    return {8, 8, {plain(1, "Paper", paper), plain(2, "Empty", RgbaImage(8, 8))}};
}

Document seeThrough()
{
    return {6, 4, {plain(1, "Glass", filled(6, 4, [](int x, int) {
                return x < 3 ? 0xFF2050A0U : 0x40FFFFFFU;
            }))}};
}

// A cor de uma camada num lugar da figura; transparente fora dela.
Rgba at(const Layer &layer, int x, int y)
{
    const int inX = x - layer.offsetX;
    const int inY = y - layer.offsetY;
    if (inX < 0 || inY < 0 || inX >= layer.pixels.width() || inY >= layer.pixels.height()) {
        return clear;
    }
    return layer.pixels.pixel(inX, inY);
}

Bytes pixelsOf(const Layer &layer)
{
    const RgbaImage image = layer.pixels.toImage();
    return {image.bytes().begin(), image.bytes().end()};
}

void checkSample(const std::expected<ReadPicture, ReadFailure> &read)
{
    QVERIFY(read.has_value());
    const Document &document = read->document;
    QCOMPARE(document.width(), 40);
    QCOMPARE(document.height(), 30);
    QCOMPARE(read->loss, ReadLoss::None);
    QCOMPARE(document.layers().size(), std::size_t {2});

    const Layer &background = document.layers().front();
    QCOMPARE(background.name, std::string("Background"));
    QCOMPARE(background.opacity, 1.0);
    QVERIFY(background.visible);
    QCOMPARE(background.blend, BlendMode::Normal);
    QCOMPARE(at(background, 0, 0), rgba(0xFF000040U));
    QCOMPARE(at(background, 39, 29), rgba(0xFF000040U | (39U * 6 << 16U) | (29U * 8 << 8U)));

    const Layer &dot = document.layers().back();
    QCOMPARE(dot.name, std::string(accentedName));
    QCOMPARE(dot.opacity, 128 / 255.0);
    QCOMPARE(dot.blend, BlendMode::Multiply);
    QVERIFY(!dot.visible);
    QCOMPARE(at(dot, 27, -1), rgba(0x80FF0000U));
    QCOMPARE(at(dot, 32, 4), rgba(0x80FF0000U));
    QCOMPARE(at(dot, 26, -1), clear);
    QCOMPARE(at(dot, 33, 4), clear);
}

} // namespace

class PsdTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void packBitsPacksRunsAndLiterals()
    {
        QCOMPARE(packBits(Bytes {7, 7, 7, 7, 7}), (Bytes {0xFC, 7}));
        QCOMPARE(packBits(Bytes {1, 2, 3}), (Bytes {2, 1, 2, 3}));
        QVERIFY(packBits(Bytes {}).empty());
    }

    void unpackingStopsAtTheEndOfTheRow()
    {
        Bytes row(4, 9);
        // um bloco de 128 repetições para uma linha de 4
        unpackBits(Bytes {0x81, 5}, row);
        QCOMPARE(row, (Bytes {5, 5, 5, 5}));
        unpackBits(Bytes {6, 1, 2}, row);
        QCOMPARE(row, (Bytes {1, 2, 5, 5}));
    }

    void whatIsWrittenIsReadBackLayerByLayer() { checkSample(readPsd(writePsd(sample()))); }

    void aFileSavedBy1xOpensWithItsLayers()
    {
        checkSample(readPsd(fixture("written_by_1x_sample.psd")));
    }

    // O 1.x abre o que o 2.0 salva porque os bytes são os mesmos que ele salvaria.
    void writesTheSameBytesAs1x_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<int>("picture");
        QTest::newRow("layers") << u"written_by_1x_sample.psd"_s << 0;
        QTest::newRow("empty layer") << u"written_by_1x_empty_layer.psd"_s << 1;
        QTest::newRow("see-through") << u"written_by_1x_transparent.psd"_s << 2;
    }

    void writesTheSameBytesAs1x()
    {
        QFETCH(QString, file);
        QFETCH(int, picture);
        const auto document = [picture] {
            switch (picture) {
            case 0:
                return sample();
            case 1:
                return withEmptyLayer();
            default:
                return seeThrough();
            }
        }();
        const Bytes expected = fixture(file.toUtf8().constData());
        QVERIFY(!expected.empty());
        QVERIFY(writePsd(document) == expected);
    }

    void aLayerWithNothingInItSurvives()
    {
        const auto read = readPsd(writePsd(withEmptyLayer()));
        QVERIFY(read.has_value());
        const auto &layers = read->document.layers();
        QCOMPARE(layers.size(), std::size_t {2});
        QCOMPARE(layers[0].name, std::string("Paper"));
        QCOMPARE(layers[1].name, std::string("Empty"));
        QCOMPARE(at(layers[1], 4, 4), clear);
    }

    void aFileCutShortNeverReadsPastItsEnd()
    {
        const Bytes bytes = writePsd(sample());
        int refused = 0;
        for (std::size_t length = 0; length < bytes.size(); length += 7) {
            const auto read = readPsd(std::span(bytes).first(length));
            if (read.has_value()) {
                // só a figura pronta pode faltar: as camadas vêm inteiras
                QCOMPARE(read->document.layers().size(), std::size_t {2});
            } else {
                QCOMPARE(read.error(), ReadFailure::NotAPicture);
                ++refused;
            }
        }
        QVERIFY(refused > 100);
    }

    void whatIsNotAPsdIsRefused()
    {
        QCOMPARE(readPsd(Bytes(64, 1)).error(), ReadFailure::NotAPicture);
        QCOMPARE(readPsd(Bytes {}).error(), ReadFailure::NotAPicture);
    }

    void aPsdLargerThanAllowedIsRefusedBeforeAnyPixel()
    {
        Bytes bytes = writePsd(sample());
        // a altura fica no byte 14 do cabeçalho, big endian
        const auto height = static_cast<std::uint32_t>(maxPictureSide + 1);
        bytes[14] = static_cast<std::uint8_t>(height >> 24U);
        bytes[15] = static_cast<std::uint8_t>(height >> 16U);
        bytes[16] = static_cast<std::uint8_t>(height >> 8U);
        bytes[17] = static_cast<std::uint8_t>(height);
        QCOMPARE(readPsd(bytes).error(), ReadFailure::TooLarge);
    }

    // Cada camada pede o dobro do que ocupa enquanto é lida: os canais e a imagem montada.
    void aFileThatAsksForMoreMemoryThanAllowedIsRefused()
    {
        const auto opaque = [](int, int) { return 0xFF808080U; };
        // 400 bytes embaixo, 1 600 em cima
        const Bytes bytes = writePsd(Document(20, 20,
            {plain(1, "Small", filled(10, 10, opaque)),
                plain(2, "Large", filled(20, 20, opaque))}));
        constexpr std::uint64_t small = 400;
        constexpr std::uint64_t large = 1'600;
        QVERIFY(readPsd(bytes, small + large * 2).has_value());
        QCOMPARE(readPsd(bytes, small + large * 2 - 1).error(), ReadFailure::TooLarge);
        // a de cima sozinha caberia: o que a de baixo já ocupa conta
        QCOMPARE(readPsd(bytes, large * 2).error(), ReadFailure::TooLarge);
    }

    void kindsNotReadLayerByLayerAreUnsupported()
    {
        Bytes psb = writePsd(sample());
        psb[5] = 2;
        QCOMPARE(readPsd(psb).error(), ReadFailure::Unsupported);

        Bytes lab = writePsd(sample());
        lab[25] = 9;
        QCOMPARE(readPsd(lab).error(), ReadFailure::Unsupported);

        Bytes deep = writePsd(sample());
        deep[23] = 32;
        QCOMPARE(readPsd(deep).error(), ReadFailure::Unsupported);
    }

    // ImageMagick escreve outros jeitos: ZIP, com e sem previsão, 16 bits, tons de cinza.
    void filesOfImageMagickOpen_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("pixels");
        QTest::addColumn<bool>("simplified");
        QTest::newRow("8 bits, RLE")
            << u"imagemagick_rgb8_rle.psd"_s << u"imagemagick_rgb.rgba"_s << false;
        QTest::newRow("8 bits, ZIP")
            << u"imagemagick_rgb8_zip.psd"_s << u"imagemagick_rgb.rgba"_s << false;
        QTest::newRow("16 bits, RLE")
            << u"imagemagick_rgb16_rle.psd"_s << u"imagemagick_rgb.rgba"_s << true;
        QTest::newRow("16 bits, ZIP")
            << u"imagemagick_rgb16_zip.psd"_s << u"imagemagick_rgb.rgba"_s << true;
        QTest::newRow("gray") << u"imagemagick_gray8.psd"_s << u"imagemagick_gray.rgba"_s << false;
    }

    void filesOfImageMagickOpen()
    {
        QFETCH(QString, file);
        QFETCH(QString, pixels);
        QFETCH(bool, simplified);
        const auto read = readPsd(fixture(file.toUtf8().constData()));
        QVERIFY(read.has_value());
        QCOMPARE(read->loss, simplified ? ReadLoss::Simplified : ReadLoss::None);
        QCOMPARE(read->document.width(), 12);
        QCOMPARE(read->document.height(), 8);
        QCOMPARE(read->document.layers().size(), std::size_t {1});
        QVERIFY(pixelsOf(read->document.layers().front()) == fixture(pixels.toUtf8().constData()));
    }

    // O 1.x abria CMYK achatado pelo pacote image; os pixels são os que ele mostrava.
    void cmykOpensFlattenedAs1xShowedIt_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("pixels");
        QTest::newRow("8 bits") << u"handmade_cmyk8.psd"_s << u"handmade_cmyk8_by_1x.rgba"_s;
        QTest::newRow("8 bits, RLE")
            << u"handmade_cmyk8_rle.psd"_s << u"handmade_cmyk8_rle_by_1x.rgba"_s;
        QTest::newRow("16 bits") << u"handmade_cmyk16.psd"_s << u"handmade_cmyk16_by_1x.rgba"_s;
    }

    void cmykOpensFlattenedAs1xShowedIt()
    {
        QFETCH(QString, file);
        QFETCH(QString, pixels);
        const auto read = readPsd(fixture(file.toUtf8().constData()));
        QVERIFY(read.has_value());
        QCOMPARE(read->loss, ReadLoss::Flattened);
        QCOMPARE(read->document.layers().size(), std::size_t {1});
        QVERIFY(pixelsOf(read->document.layers().front()) == fixture(pixels.toUtf8().constData()));
    }

    // O pacote image do 1.x quebrava num CMYK com transparência; aqui o quinto canal é o alfa.
    void cmykWithAFifthChannelHasTransparency()
    {
        const auto read = readPsd(fixture("handmade_cmyk8_alpha.psd"));
        QVERIFY(read.has_value());
        const Bytes shown = pixelsOf(read->document.layers().front());
        Bytes expected = fixture("handmade_cmyk8_by_1x.rgba");
        QCOMPARE(shown.size(), expected.size());
        for (std::size_t pixel = 0; pixel < expected.size() / 4; ++pixel) {
            expected[pixel * 4 + 3] = pixel % 12 < 6 ? 255 : 128;
        }
        QVERIFY(shown == expected);
    }

    void layersOfImageMagickKeepTheirNamesAndPlaces()
    {
        const auto read = readPsd(fixture("imagemagick_layers.psd"));
        QVERIFY(read.has_value());
        const auto &layers = read->document.layers();
        QCOMPARE(layers.size(), std::size_t {2});
        QCOMPARE(layers[0].name, std::string("Ground"));
        QCOMPARE(layers[1].name, std::string("Dot"));
        QCOMPARE(layers[1].offsetX, 6);
        QCOMPARE(layers[1].offsetY, 3);
        QVERIFY(pixelsOf(layers[0]) == fixture("imagemagick_rgb.rgba"));
        QVERIFY(pixelsOf(layers[1]) == fixture("imagemagick_dot.rgba"));
    }
};

QTEST_APPLESS_MAIN(PsdTest)
#include "tst_psd.moc"
