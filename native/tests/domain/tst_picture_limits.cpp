#include "domain/picture_limits.h"

#include <QTest>

#include <limits>

using namespace click::domain;

class PictureLimitsTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void largestPictureNeedsMoreThanAnIntOfBytes()
    {
        const std::int64_t bytes = pictureBytes(maxPictureSide, maxPictureSide);
        QCOMPARE(bytes, std::int64_t {3'600'000'000});
        QVERIFY(bytes > std::numeric_limits<int>::max());
    }

    void sizeIsValidOnlyInsideTheLimits_data()
    {
        QTest::addColumn<int>("width");
        QTest::addColumn<int>("height");
        QTest::addColumn<bool>("valid");

        QTest::newRow("one pixel") << 1 << 1 << true;
        QTest::newRow("largest") << maxPictureSide << maxPictureSide << true;
        QTest::newRow("zero width") << 0 << 10 << false;
        QTest::newRow("negative height") << 10 << -1 << false;
        QTest::newRow("too wide") << maxPictureSide + 1 << 10 << false;
        QTest::newRow("too tall") << 10 << maxPictureSide + 1 << false;
    }

    void sizeIsValidOnlyInsideTheLimits()
    {
        QFETCH(int, width);
        QFETCH(int, height);
        QFETCH(bool, valid);
        QCOMPARE(isValidPictureSize(width, height), valid);
    }
};

QTEST_APPLESS_MAIN(PictureLimitsTest)
#include "tst_picture_limits.moc"
