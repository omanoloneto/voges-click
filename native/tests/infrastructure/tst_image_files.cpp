#include "domain/picture_limits.h"
#include "infrastructure/image_files.h"
#include "infrastructure/psd_writer.h"

#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QImageWriter>
#include <QTemporaryDir>
#include <QTest>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <vector>

using namespace click::application;
using namespace click::domain;
using namespace click::infrastructure;
using namespace Qt::StringLiterals;

namespace {

using Bytes = std::vector<std::uint8_t>;

constexpr Rgba red {.r = 255, .g = 0, .b = 0, .a = 255};
constexpr Rgba white {.r = 255, .g = 255, .b = 255, .a = 255};

Bytes fixture(const QString &name)
{
    QFile file(QString::fromUtf8(CLICK_FIXTURES_DIR) + name);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray data = file.readAll();
    return {data.begin(), data.end()};
}

RgbaImage imageOf(int width, int height, const Bytes &pixels)
{
    RgbaImage image(width, height);
    std::ranges::copy(pixels, image.bytes().begin());
    return image;
}

Document flat(const RgbaImage &image)
{
    return {image.width(), image.height(),
        {{.id = 1, .name = "Layer", .pixels = TiledImage::fromImage(image)}}};
}

Bytes pixelsOf(const ReadPicture &picture)
{
    const RgbaImage image = picture.document.layers().front().pixels.toImage();
    return {image.bytes().begin(), image.bytes().end()};
}

Bytes encoded(const QImage &image, const char *format)
{
    QByteArray data;
    QBuffer buffer(&data);
    buffer.open(QIODevice::WriteOnly);
    QImageWriter(&buffer, format).write(image);
    return {data.begin(), data.end()};
}

} // namespace

class ImageFilesTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void everyFormatOpensWithItsPixels_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("pixels");
        // o Qt lê TIFF e ICO em alfa pré-multiplicado: o pixel meio transparente perde um passo
        QTest::addColumn<int>("tolerance");
        const QString seeThrough = u"/images/picture.rgba"_s;
        const QString opaque = u"/images/opaque.rgba"_s;
        QTest::newRow("PNG") << u"/images/picture.png"_s << seeThrough << 0;
        QTest::newRow("TGA") << u"/images/picture.tga"_s << seeThrough << 0;
        QTest::newRow("TGA, RLE") << u"/images/tga_rle.tga"_s << seeThrough << 0;
        QTest::newRow("TIFF") << u"/images/picture.tiff"_s << seeThrough << 1;
        QTest::newRow("WebP") << u"/images/picture.webp"_s << seeThrough << 0;
        QTest::newRow("ICO") << u"/images/picture.ico"_s << seeThrough << 1;
        QTest::newRow("BMP") << u"/images/picture.bmp"_s << opaque << 0;
        QTest::newRow("GIF") << u"/images/picture.gif"_s << opaque << 0;
    }

    void everyFormatOpensWithItsPixels()
    {
        QFETCH(QString, file);
        QFETCH(QString, pixels);
        QFETCH(int, tolerance);
        const auto read = ImageFileReader::read(fixture(file));
        QVERIFY(read.has_value());
        QCOMPARE(read->loss, ReadLoss::None);
        QCOMPARE(read->document.width(), 6);
        QCOMPARE(read->document.height(), 4);
        QCOMPARE(read->document.layers().size(), std::size_t {1});
        const Bytes shown = pixelsOf(*read);
        const Bytes expected = fixture(pixels);
        QCOMPARE(shown.size(), expected.size());
        for (std::size_t at = 0; at < shown.size(); ++at) {
            QVERIFY2(
                std::abs(shown[at] - expected[at]) <= tolerance, qPrintable(QString::number(at)));
        }
    }

    void pngKeepsStraightAlphaAtATileBoundary()
    {
        QImage image(tileSize + 1, tileSize + 1, QImage::Format_RGBA8888);
        image.fill(Qt::transparent);
        image.setPixel(tileSize - 1, 0, qRgba(200, 100, 70, 1));
        image.setPixel(tileSize, tileSize, qRgba(1, 2, 3, 128));

        const auto read = ImageFileReader::read(encoded(image, "png"));

        QVERIFY(read.has_value());
        const auto &pixels = read->document.layers().front().pixels;
        QCOMPARE(pixels.tiles().size(), std::size_t {2});
        QCOMPARE(pixels.pixel(tileSize - 1, 0), (Rgba {.r = 200, .g = 100, .b = 70, .a = 1}));
        QCOMPARE(pixels.pixel(tileSize, tileSize), (Rgba {.r = 1, .g = 2, .b = 3, .a = 128}));
    }

    void aFileIsReadFromItsPath()
    {
        const auto read = ImageFileReader().readFile(
            std::filesystem::path(CLICK_FIXTURES_DIR "/images/picture.png"));
        QVERIFY(read.has_value());
        QCOMPARE(read->document.width(), 6);
        QCOMPARE(ImageFileReader()
                     .readFile(std::filesystem::path(CLICK_FIXTURES_DIR "/none.png"))
                     .error(),
            ReadFailure::CouldNotRead);
    }

    void aPhotoTakenWithTheCameraTurnedOpensUpright()
    {
        const auto read = ImageFileReader::read(fixture(u"/images/turned.jpg"_s));
        QVERIFY(read.has_value());
        QCOMPARE(read->document.width(), 6);
        QCOMPARE(read->document.height(), 4);
        const Bytes shown = pixelsOf(*read);
        const Bytes expected = fixture(u"/images/opaque.rgba"_s);
        QCOMPARE(shown.size(), expected.size());
        // JPEG perde um pouco mesmo na qualidade máxima
        for (std::size_t at = 0; at < shown.size(); ++at) {
            QVERIFY2(std::abs(shown[at] - expected[at]) <= 12, qPrintable(QString::number(at)));
        }
    }

    void aPsdOpensWithItsLayers()
    {
        const RgbaImage dot = imageOf(1, 1, {0, 0, 255, 255});
        const Document picture(4, 4,
            {{.id = 1, .name = "Paper", .pixels = TiledImage::filled(4, 4, white)},
                {.id = 2, .name = "Dot", .pixels = TiledImage::fromImage(dot)}});
        const auto read = ImageFileReader::read(writePsd(picture));
        QVERIFY(read.has_value());
        QCOMPARE(read->loss, ReadLoss::None);
        QCOMPARE(read->document.layers().size(), std::size_t {2});
    }

    void aPsdOfAKindNotReadIsUnsupported()
    {
        Bytes lab = writePsd(flat(imageOf(1, 1, {1, 2, 3, 255})));
        // o modo de cor fica no byte 25 do cabeçalho; 9 é Lab
        lab[25] = 9;
        QCOMPARE(ImageFileReader::read(lab).error(), ReadFailure::Unsupported);
    }

    void aCmykPsdOpensFlattened()
    {
        const auto read = ImageFileReader::read(fixture(u"/psd/handmade_cmyk8.psd"_s));
        QVERIFY(read.has_value());
        QCOMPARE(read->loss, ReadLoss::Flattened);
    }

    void whatIsNotAPictureIsRefused()
    {
        QCOMPARE(ImageFileReader::read(Bytes(64, 1)).error(), ReadFailure::NotAPicture);
        QCOMPARE(ImageFileReader::read(Bytes {}).error(), ReadFailure::NotAPicture);
    }

    void aPictureLargerThanAllowedIsRefused()
    {
        QImage wide(maxPictureSide + 1, 1, QImage::Format_RGB888);
        wide.fill(Qt::white);
        QCOMPARE(ImageFileReader::read(encoded(wide, "png")).error(), ReadFailure::TooLarge);
    }

    void pngKeepsEveryPixelAsItIs()
    {
        const RgbaImage picture = imageOf(6, 4, fixture(u"/images/picture.rgba"_s));
        const auto written = ImageFileWriter().write(flat(picture), SaveFormat::Png);
        QVERIFY(written.has_value());
        const auto read = ImageFileReader::read(*written);
        QVERIFY(read.has_value());
        QVERIFY(pixelsOf(*read) == fixture(u"/images/picture.rgba"_s));
    }

    void jpegAndBmpLaySeeThroughPixelsOverWhite()
    {
        const Document picture = flat(imageOf(2, 1, {255, 0, 0, 255, 0, 0, 255, 0}));
        const auto bmp = ImageFileWriter().write(picture, SaveFormat::Bmp);
        QVERIFY(bmp.has_value());
        const auto read = ImageFileReader::read(*bmp);
        QVERIFY(read.has_value());
        QCOMPARE(read->document.layers().front().pixels.pixel(0, 0), red);
        QCOMPARE(read->document.layers().front().pixels.pixel(1, 0), white);

        const auto jpeg = ImageFileWriter().write(picture, SaveFormat::Jpeg);
        QVERIFY(jpeg.has_value());
        const auto readJpeg = ImageFileReader::read(*jpeg);
        QVERIFY(readJpeg.has_value());
        QCOMPARE(readJpeg->document.width(), 2);
    }

    void psdIsSavedWithItsLayers()
    {
        const Document picture(2, 2,
            {{.id = 1, .name = "A", .pixels = TiledImage::filled(2, 2, white)},
                {.id = 2, .name = "B", .pixels = TiledImage::filled(2, 2, red)}});
        const auto written = ImageFileWriter().write(picture, SaveFormat::Psd);
        QVERIFY(written.has_value());
        QVERIFY(*written == writePsd(picture));
    }

    void aSavedFileHoldsTheBytesOfItsFormat()
    {
        const QTemporaryDir folder;
        const Document picture = flat(imageOf(1, 1, {255, 0, 0, 255}));
        const std::filesystem::path path((folder.path() + u"/picture.png"_s).toStdU16String());
        QVERIFY(ImageFileWriter().writeFile(picture, SaveFormat::Png, path).has_value());
        const auto read = ImageFileReader().readFile(path);
        QVERIFY(read.has_value());
        QCOMPARE(pixelsOf(*read), (Bytes {255, 0, 0, 255}));
    }

    void aFileThatCannotBeWrittenIsReportedAndLeftAsItWas()
    {
        const QTemporaryDir folder;
        const Document picture = flat(imageOf(1, 1, {255, 0, 0, 255}));
        const std::filesystem::path path(
            (folder.path() + u"/missing/picture.png"_s).toStdU16String());
        QCOMPARE(ImageFileWriter().writeFile(picture, SaveFormat::Png, path).error(),
            WriteFailure::CouldNotWrite);
        QVERIFY(!std::filesystem::exists(path));
    }
};

QTEST_GUILESS_MAIN(ImageFilesTest)
#include "tst_image_files.moc"
