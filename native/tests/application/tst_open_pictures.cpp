#include "application/open_pictures.h"

#include <QTest>

using namespace click::application;
using namespace click::domain;

namespace {

Document sheet(int width)
{
    return {width, 4, {{.id = 1, .name = "Layer", .pixels = TiledImage::transparent(width, 4)}}};
}

PictureSource named(const char *name)
{
    return {.name = name, .path = std::nullopt, .format = SaveFormat::Png};
}

OpenPictures pictures()
{
    return OpenPictures([] { return sheet(1); });
}

} // namespace

class OpenPicturesTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void startsWithAnUntouchedBlankPicture()
    {
        const OpenPictures open = pictures();
        QCOMPARE(open.count(), std::size_t {1});
        QVERIFY(open.active().isUntouched());
    }

    void aFileTakesThePlaceOfTheUntouchedPicture()
    {
        OpenPictures open = pictures();
        const auto replaced = open.open(sheet(2), named("a.png"), "/a.png");
        QVERIFY(replaced != nullptr);
        QCOMPARE(open.count(), std::size_t {1});
        QCOMPARE(open.active().history.picture().width(), 2);
        // a próxima camada nova é a "Camada 2"
        QCOMPARE(open.active().layersAdded, 1);
    }

    void aTouchedPictureStaysAndTheFileGoesInFront()
    {
        OpenPictures open = pictures();
        open.active().history.commit(sheet(3));
        QVERIFY(!open.active().isUntouched());
        QVERIFY(open.open(sheet(2), named("a.png"), "/a.png") == nullptr);
        QCOMPARE(open.count(), std::size_t {2});
        QCOMPARE(open.activeIndex(), std::size_t {1});
    }

    void aNewPictureIsNeverTakenOver()
    {
        OpenPictures open = pictures();
        open.add(sheet(5));
        QVERIFY(!open.active().isUntouched());
        QVERIFY(open.open(sheet(2), {}, std::nullopt) == nullptr);
        QCOMPARE(open.count(), std::size_t {3});
    }

    void anOpenFileComesToTheFront()
    {
        OpenPictures open = pictures();
        static_cast<void>(open.open(sheet(2), named("a.png"), "/a.png"));
        open.add(sheet(5));
        QVERIFY(open.showFile("/a.png"));
        QCOMPARE(open.activeIndex(), std::size_t {0});
        QVERIFY(!open.showFile("/b.png"));
    }

    void nextAndPreviousGoRound()
    {
        OpenPictures open = pictures();
        open.add(sheet(2));
        open.add(sheet(3));
        open.next();
        QCOMPARE(open.activeIndex(), std::size_t {0});
        open.previous();
        QCOMPARE(open.activeIndex(), std::size_t {2});
    }

    void closingKeepsThePictureInFrontWhenItCan()
    {
        OpenPictures open = pictures();
        open.add(sheet(2));
        open.add(sheet(3));
        open.activate(2);
        const auto closed = open.close(0);
        QCOMPARE(closed->history.picture().width(), 1);
        QCOMPARE(open.active().history.picture().width(), 3);
        static_cast<void>(open.close(1));
        QCOMPARE(open.active().history.picture().width(), 2);
    }

    void closingTheLastLeavesAFreshBlankPicture()
    {
        OpenPictures open = pictures();
        static_cast<void>(open.open(sheet(2), named("a.png"), "/a.png"));
        static_cast<void>(open.close(0));
        QCOMPARE(open.count(), std::size_t {1});
        QVERIFY(open.active().isUntouched());
        QVERIFY(open.close(7) == nullptr);
    }
};

QTEST_GUILESS_MAIN(OpenPicturesTest)
#include "tst_open_pictures.moc"
