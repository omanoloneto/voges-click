#include "infrastructure/qt_image_clipboard.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QImage>
#include <QTest>

using namespace click::application;
using namespace click::domain;
using namespace click::infrastructure;

class QtImageClipboardTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void aCopyComesBackWithItsPixelsAndItsMark()
    {
        RgbaImage dot(2, 1);
        dot.setPixel(0, 0, {.r = 255, .g = 0, .b = 0, .a = 255});
        QtImageClipboard clipboard;
        clipboard.write(dot, 7);
        const auto pasted = clipboard.read();
        QVERIFY(pasted.has_value());
        QCOMPARE(pasted->mark, std::optional<std::uint64_t> {7});
        QCOMPARE(pasted->pixels.width(), 2);
        QCOMPARE(pasted->pixels.pixel(0, 0), (Rgba {.r = 255, .g = 0, .b = 0, .a = 255}));
        QCOMPARE(pasted->pixels.pixel(1, 0).a, std::uint8_t {0});
    }

    void aPictureFromAnotherAppHasNoMark()
    {
        QImage image(3, 3, QImage::Format_RGBA8888);
        image.fill(Qt::blue);
        QGuiApplication::clipboard()->setImage(image);
        const auto pasted = QtImageClipboard().read();
        QVERIFY(pasted.has_value());
        QCOMPARE(pasted->mark, std::nullopt);
    }

    void textIsNotAPicture()
    {
        QGuiApplication::clipboard()->setText(QStringLiteral("words"));
        QCOMPARE(QtImageClipboard().read().error(), PasteFailure::Empty);
    }
};

QTEST_MAIN(QtImageClipboardTest)
#include "tst_qt_image_clipboard.moc"
