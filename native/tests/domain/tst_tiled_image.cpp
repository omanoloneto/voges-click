#include "domain/picture_limits.h"
#include "domain/tiled_image.h"

#include <QTest>

#include <array>
#include <optional>
#include <set>

using namespace click::domain;

namespace {

constexpr Rgba clear {};
constexpr Rgba white {.r = 255, .g = 255, .b = 255, .a = 255};
constexpr Rgba red {.r = 255, .g = 0, .b = 0, .a = 255};
constexpr Rgba blue {.r = 0, .g = 0, .b = 255, .a = 255};

RgbaImage plain(int width, int height, Rgba color)
{
    RgbaImage image(width, height);
    image.fill(color);
    return image;
}

void paintRect(RgbaImage &image, const PixelRect &rect, Rgba color)
{
    for (int y = rect.top; y < rect.bottom; ++y) {
        for (int x = rect.left; x < rect.right; ++x) {
            image.setPixel(x, y, color);
        }
    }
}

// Para cada tile de after, se é o mesmo objeto do tile de before na mesma posição.
std::vector<bool> sameTiles(const TiledImage &before, const TiledImage &after)
{
    const auto was = before.tiles();
    const auto now = after.tiles();
    std::vector<bool> same;
    same.reserve(now.size());
    for (std::size_t i = 0; i < now.size(); ++i) {
        same.push_back(i < was.size() && now[i] == was[i]);
    }
    return same;
}

} // namespace

class TiledImageTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void tileIs256PixelsWide() { QCOMPARE(tileSize, 256); }

    void anImageIsCutIntoTilesAndComesBackWhole()
    {
        RgbaImage source = plain(525, 275, white);
        // no canto que quatro tiles dividem
        paintRect(source, {.left = 250, .top = 250, .right = 262, .bottom = 262}, red);
        // na última coluna, que é estreita
        paintRect(source, {.left = 520, .top = 0, .right = 525, .bottom = 5}, blue);

        const TiledImage pixels = TiledImage::fromImage(source);

        QCOMPARE(pixels.width(), 525);
        QCOMPARE(pixels.height(), 275);
        QCOMPARE(pixels.tiles().size(), std::size_t {6});
        QVERIFY(pixels.toImage() == source);
        QCOMPARE(pixels.pixel(255, 255), red);
        QCOMPARE(pixels.pixel(256, 256), red);
        QCOMPARE(pixels.pixel(249, 250), white);
        QCOMPARE(pixels.pixel(522, 2), blue);
    }

    void anImportSharesMatchingTilesAndAnEditSeparatesOnlyOne()
    {
        RgbaImage source = plain(4 * tileSize, tileSize, white);
        for (int column = 0; column < 4; ++column) {
            source.setPixel(column * tileSize + 13, 27, blue);
        }
        source.setPixel(2 * tileSize - 1, tileSize - 1, red);
        const TiledImage image = TiledImage::fromImage(source);

        const auto tiles = image.tiles();
        QCOMPARE(tiles.size(), std::size_t {4});
        QCOMPARE(tiles[0], tiles[2]);
        QCOMPARE(tiles[0], tiles[3]);
        QVERIFY(tiles[0] != tiles[1]);
        QVERIFY(image.toImage() == source);

        const auto edited = image.patched(plain(1, 1, red), 2 * tileSize + 13, 27);
        QCOMPARE(sameTiles(image, edited), (std::vector {true, true, false, true}));
        QCOMPARE(edited.pixel(13, 27), blue);
        QCOMPARE(edited.pixel(2 * tileSize + 13, 27), red);
        QVERIFY(image.toImage() == source);
    }

    void importingRgbaIgnoresPaddingAtTheEndOfEachRow()
    {
        constexpr std::array<std::uint8_t, 16> rows {
            255, 0, 0, 255, 1, 2, 3, 4, 0, 0, 255, 255, 5, 6, 7, 8};
        const TiledImage image = TiledImage::fromRgba(1, 2, rows, 8);
        QCOMPARE(image.pixel(0, 0), red);
        QCOMPARE(image.pixel(0, 1), blue);
        QCOMPARE(image.tiles().front()->pixel(1, 0), clear);
    }

    void anImportSkipsTransparentTilesAndSharesMatchingEdges()
    {
        RgbaImage source(2 * tileSize + 1, 2 * tileSize);
        source.setPixel(2 * tileSize, 0, red);
        source.setPixel(2 * tileSize, tileSize, red);

        const TiledImage image = TiledImage::fromImage(source);

        const auto tiles = image.tiles();
        QCOMPARE(tiles.size(), std::size_t {2});
        QCOMPARE(tiles[0], tiles[1]);
        QVERIFY(image.toImage() == source);
    }

    void aPatchMakesAgainOnlyTheTilesItTouches()
    {
        const TiledImage before = TiledImage::filled(525, 275, white);
        const auto was = before.tiles();
        QCOMPARE(was.size(), std::size_t {6});
        // tiles de uma cor e um tamanho são um tile só
        QCOMPARE(std::set(was.begin(), was.end()).size(), std::size_t {4});

        // em cima da divisa entre os dois primeiros tiles
        const TiledImage after = before.patched(plain(10, 10, red), 251, 100);

        QCOMPARE(sameTiles(before, after), (std::vector {false, false, true, true, true, true}));
        QCOMPARE(after.pixel(250, 105), white);
        QCOMPARE(after.pixel(251, 100), red);
        QCOMPARE(after.pixel(255, 109), red);
        QCOMPARE(after.pixel(256, 100), red);
        QCOMPARE(after.pixel(260, 109), red);
        QCOMPARE(after.pixel(261, 105), white);
        // a imagem de onde ela veio nunca muda
        QCOMPARE(before.pixel(256, 105), white);
    }

    void aPatchKeepsTheTilesItIsSaidToLeaveAsTheyWere()
    {
        const TiledImage before = TiledImage::fromImage(plain(512, 512, white));
        QCOMPARE(before.tiles().size(), std::size_t {4});
        // do tamanho da imagem, mas diferente só em dois cantos
        RgbaImage patch = plain(512, 512, white);
        paintRect(patch, {.left = 10, .top = 10, .right = 20, .bottom = 20}, red);
        paintRect(patch, {.left = 500, .top = 500, .right = 510, .bottom = 510}, blue);

        const TiledImage after = before.patched(
            patch, 0, 0, [](const PixelRect &area) { return area.left == area.top; });

        QCOMPARE(sameTiles(before, after), (std::vector {false, true, true, false}));
        QCOMPARE(after.pixel(15, 15), red);
        QCOMPARE(after.pixel(505, 505), blue);
        QCOMPARE(after.pixel(400, 100), white);
    }

    void aPatchHangingOutOfTheImageIsCut()
    {
        const TiledImage image =
            TiledImage::transparent(100, 100).patched(plain(20, 20, red), 90, -10);

        QCOMPARE(image.pixel(90, 0), red);
        QCOMPARE(image.pixel(99, 9), red);
        QCOMPARE(image.pixel(89, 0), clear);
        QCOMPARE(image.pixel(99, 10), clear);
        QCOMPARE(image.opaqueBounds(),
            std::optional(PixelRect {.left = 90, .top = 0, .right = 100, .bottom = 10}));
    }

    void aPatchOutsideTheImageChangesNothing()
    {
        const TiledImage before = TiledImage::filled(100, 100, white);
        const TiledImage after = before.patched(plain(10, 10, red), 200, 200);
        QCOMPARE(sameTiles(before, after), (std::vector {true}));
    }

    void growingAndCroppingKeepTheTilesThatStayWhole()
    {
        const TiledImage image = TiledImage::fromImage(plain(375, 200, red));
        const auto tiles = image.tiles();
        QCOMPARE(tiles.size(), std::size_t {2});

        // mais espaço à esquerda e em cima: nenhum tile sai do lugar na camada
        const TiledImage grown =
            image.resized({.left = -75, .top = -50, .right = 375, .bottom = 200});
        QCOMPARE(grown.width(), 450);
        QCOMPARE(grown.height(), 250);
        QCOMPARE(grown.tiles(), tiles);
        QCOMPARE(grown.pixel(74, 125), clear);
        QCOMPARE(grown.pixel(125, 49), clear);
        QCOMPARE(grown.pixel(75, 50), red);
        QCOMPARE(grown.pixel(449, 249), red);

        const TiledImage back = grown.resized({.left = 75, .top = 50, .right = 450, .bottom = 250});
        QCOMPARE(back.width(), 375);
        QCOMPARE(back.height(), 200);
        QCOMPARE(back.tiles(), tiles);
        QCOMPARE(back.pixel(0, 0), red);
        QCOMPARE(back.pixel(374, 199), red);
    }

    void aCutThroughATileMakesThatOneAgain()
    {
        const TiledImage image = TiledImage::fromImage(plain(375, 200, red));

        const TiledImage cut = image.resized({.left = 25, .top = 25, .right = 250, .bottom = 175});

        QCOMPARE(cut.width(), 225);
        QCOMPARE(cut.height(), 150);
        QCOMPARE(cut.tiles().size(), std::size_t {1});
        QVERIFY(cut.tiles().front() != image.tiles().front());
        QCOMPARE(cut.pixel(0, 0), red);
        QCOMPARE(cut.pixel(224, 149), red);
    }

    void whatWasCutOffDoesNotComeBackWhenTheImageGrowsAgain()
    {
        const TiledImage image = TiledImage::fromImage(plain(200, 200, red));

        const TiledImage cut = image.resized({.left = 0, .top = 0, .right = 100, .bottom = 100});
        const TiledImage grown = cut.resized({.left = 0, .top = 0, .right = 200, .bottom = 200});

        QCOMPARE(grown.pixel(99, 99), red);
        QCOMPARE(grown.pixel(100, 99), clear);
        QCOMPARE(grown.pixel(150, 150), clear);
    }

    void growingToTheRightKeepsEveryTile()
    {
        const TiledImage narrow = TiledImage::fromImage(plain(250, 250, white));

        const TiledImage wider = narrow.resized({.left = 0, .top = 0, .right = 375, .bottom = 250});

        QCOMPARE(wider.tiles(), narrow.tiles());
        QCOMPARE(wider.pixel(125, 125), white);
        QCOMPARE(wider.pixel(252, 125), clear);
        QCOMPARE(wider.pixel(300, 125), clear);
    }

    void whatIsTransparentHasNoTilesWhateverItsSize()
    {
        const TiledImage empty = TiledImage::transparent(maxPictureSide, maxPictureSide);
        QVERIFY(empty.tiles().empty());

        const TiledImage dotted = empty.patched(plain(10, 10, red), 20000, 20000);

        QCOMPARE(dotted.tiles().size(), std::size_t {1});
        const RgbaImage around =
            dotted.region({.left = 19995, .top = 19995, .right = 20015, .bottom = 20015});
        QCOMPARE(around.pixel(4, 4), clear);
        QCOMPARE(around.pixel(5, 5), red);
        QCOMPARE(around.pixel(14, 14), red);
        QCOMPARE(around.pixel(15, 15), clear);
    }

    void erasingATileGivesItsMemoryBack()
    {
        const TiledImage painted =
            TiledImage::transparent(600, 600).patched(plain(10, 10, red), 300, 300);
        QCOMPARE(painted.tiles().size(), std::size_t {1});

        const TiledImage erased = painted.patched(plain(10, 10, clear), 300, 300);

        QVERIFY(erased.tiles().empty());
    }

    void aTransparentFillHasNoTiles()
    {
        QVERIFY(TiledImage::filled(600, 600, clear).tiles().empty());
    }

    void theBoxOfWhatThereIsToSeeIsFoundTileByTile()
    {
        QCOMPARE(TiledImage::transparent(750, 525).opaqueBounds(), std::nullopt);
        QCOMPARE(TiledImage::filled(750, 525, white).opaqueBounds(),
            std::optional(PixelRect {.left = 0, .top = 0, .right = 750, .bottom = 525}));

        // da primeira linha de tiles à última, passando pela do meio
        const TiledImage barred =
            TiledImage::transparent(750, 525).patched(plain(25, 290, red), 250, 225);
        QCOMPARE(barred.tiles().size(), std::size_t {6});
        QCOMPARE(barred.opaqueBounds(),
            std::optional(PixelRect {.left = 250, .top = 225, .right = 275, .bottom = 515}));

        // tile sem mais nada dentro não conta
        const TiledImage cut = barred.patched(plain(512, 256, clear), 0, 0);
        QCOMPARE(cut.opaqueBounds(),
            std::optional(PixelRect {.left = 250, .top = 256, .right = 275, .bottom = 515}));

        // espaço aberto em volta leva a caixa junto
        const TiledImage grown =
            barred.resized({.left = -125, .top = -75, .right = 750, .bottom = 525});
        QCOMPARE(grown.opaqueBounds(),
            std::optional(PixelRect {.left = 375, .top = 300, .right = 400, .bottom = 590}));
    }

    void aRegionAcrossTilesComesInOnePiece()
    {
        RgbaImage source = plain(600, 300, white);
        paintRect(source, {.left = 200, .top = 200, .right = 320, .bottom = 280}, red);
        const TiledImage pixels = TiledImage::fromImage(source);

        const RgbaImage part =
            pixels.region({.left = 190, .top = 190, .right = 330, .bottom = 290});

        QCOMPARE(part.width(), 140);
        QCOMPARE(part.height(), 100);
        QCOMPARE(part.pixel(9, 9), white);
        QCOMPARE(part.pixel(10, 10), red);
        QCOMPARE(part.pixel(129, 89), red);
        QCOMPARE(part.pixel(130, 90), white);
    }

    void eachTileSaysWhereItSits()
    {
        RgbaImage dot(1, 1);
        dot.setPixel(0, 0, red);
        // a imagem cresceu 10 px para a esquerda: os tiles começam antes dela
        const TiledImage image = TiledImage::transparent(600, 300)
                                     .patched(dot, 300, 10)
                                     .resized({.left = -10, .top = 0, .right = 600, .bottom = 300});
        const auto placed = image.placedTiles();
        QCOMPARE(placed.size(), std::size_t {1});
        QCOMPARE(placed.front().left, 256 + 10);
        QCOMPARE(placed.front().top, 0);
        QCOMPARE(placed.front().tile->pixel(300 + 10 - placed.front().left, 10), red);
    }

    void replacingOneShiftedTileSharesTheOthers()
    {
        const TiledImage before =
            TiledImage::filled(512, 256, white).resized({.left = 10, .right = 512, .bottom = 256});
        auto tiles = before.placedTiles();
        tiles.resize(1);
        QCOMPARE(tiles.front().left, -10);
        auto first = std::make_shared<Tile>(*tiles.front().tile);
        first->setPixel(10, 0, red);
        tiles.front().tile = first;
        const TiledImage after = before.withTiles(tiles);
        QCOMPARE(after.pixel(0, 0), red);
        QCOMPARE(before.pixel(0, 0), white);
        QCOMPARE(after.tiles().back(), before.tiles().back());
    }

    void aPlacedTileKeepsItsPixelsAfterTheImageIsGone()
    {
        RgbaImage dot(1, 1);
        dot.setPixel(0, 0, red);
        std::optional<TiledImage> image = TiledImage::transparent(300, 300).patched(dot, 5, 6);
        const auto placed = image->placedTiles();
        image.reset();
        QCOMPARE(placed.front().tile->pixel(5, 6), red);
    }
};

QTEST_APPLESS_MAIN(TiledImageTest)
#include "tst_tiled_image.moc"
