#include "domain/pen_stroke.h"

#include <QFile>
#include <QTest>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <vector>

using namespace click::domain;
using namespace Qt::StringLiterals;

namespace {

using Bytes = std::vector<std::uint8_t>;

std::vector<Point> wavy()
{
    return {{.x = 10, .y = 12}, {.x = 80, .y = 30}, {.x = 40, .y = 85}, {.x = 90, .y = 90}};
}

Rgba argb(std::uint32_t value)
{
    return {.r = static_cast<std::uint8_t>(value >> 16U),
        .g = static_cast<std::uint8_t>(value >> 8U),
        .b = static_cast<std::uint8_t>(value),
        .a = static_cast<std::uint8_t>(value >> 24U)};
}

Bytes fixture(const QString &name)
{
    QFile file(QString::fromUtf8(CLICK_FIXTURES_DIR "/strokes/") + name + u".rgba"_s);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray data = file.readAll();
    return {data.begin(), data.end()};
}

// O traço inteiro numa imagem side × side, como o 1.x o pinta na camada.
Bytes painted(const Pen &pen, const std::vector<Point> &points, int side, std::optional<Rgba> under)
{
    RgbaImage image(side, side);
    if (under.has_value()) {
        image.fill(*under);
    }
    PenStroke stroke(pen, points.front());
    for (std::size_t at = 1; at < points.size(); ++at) {
        static_cast<void>(stroke.add(points[at]));
    }
    stroke.paint(image, 0, 0, {.left = 0, .top = 0, .right = side, .bottom = side});
    return {image.bytes().begin(), image.bytes().end()};
}

} // namespace

class PenStrokeTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // Cada caso de stroke_reference_test.dart, pintado aqui e comparado com o
    // que o 1.2 pinta, em cor vezes alfa (a cor de um pixel quase transparente
    // não aparece). O borrão bate a poucos passos. Nas bordas duras o Skia
    // desenha o círculo das pontas e dos cantos um pouco menor, por polígono:
    // ali alguns pixels de borda diferem mais, e o lápis troca alguns pixels
    // inteiros no limite. worst é a maior diferença aceita; off, quantos bytes
    // podem passar de 2 passos.
    void paintsWhatVersion1Paints_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<int>("kind");
        QTest::addColumn<quint32>("color");
        QTest::addColumn<double>("width");
        QTest::addColumn<double>("hardness");
        QTest::addColumn<int>("worst");
        QTest::addColumn<int>("off");
        const int pencil = static_cast<int>(PenKind::Pencil);
        const int brush = static_cast<int>(PenKind::Brush);
        const int eraser = static_cast<int>(PenKind::Eraser);
        QTest::newRow("pencil 1") << u"pencil_1"_s << pencil << 0xFFE02020U << 1.0 << 1.0 << 255
                                  << 40;
        QTest::newRow("pencil 12")
            << u"pencil_12"_s << pencil << 0xFFE02020U << 12.0 << 1.0 << 255 << 20;
        QTest::newRow("pencil dot")
            << u"pencil_dot_2"_s << pencil << 0xFFE02020U << 2.0 << 1.0 << 0 << 0;
        QTest::newRow("brush hard")
            << u"brush_12_hard"_s << brush << 0xFFE02020U << 12.0 << 1.0 << 48 << 1000;
        QTest::newRow("brush half")
            << u"brush_24_half"_s << brush << 0xFF2040E0U << 24.0 << 0.5 << 6 << 1600;
        QTest::newRow("brush soft")
            << u"brush_24_soft"_s << brush << 0xFF2040E0U << 24.0 << 0.0 << 6 << 300;
        QTest::newRow("brush faint")
            << u"brush_40_soft_faint"_s << brush << 0x8020A040U << 40.0 << 0.0 << 3 << 0;
        QTest::newRow("brush dot")
            << u"brush_dot_20"_s << brush << 0xFF202020U << 20.0 << 0.3 << 8 << 600;
        QTest::newRow("brush large")
            << u"brush_160_soft"_s << brush << 0xFFE0A020U << 160.0 << 0.0 << 3 << 0;
        QTest::newRow("eraser") << u"eraser_20_half"_s << eraser << 0xFF000000U << 20.0 << 0.5 << 10
                                << 1300;
    }

    void paintsWhatVersion1Paints()
    {
        QFETCH(QString, name);
        QFETCH(int, kind);
        QFETCH(quint32, color);
        QFETCH(double, width);
        QFETCH(double, hardness);
        QFETCH(int, worst);
        QFETCH(int, off);
        std::vector<Point> points = wavy();
        int side = 100;
        std::optional<Rgba> under;
        if (name == u"pencil_dot_2"_s) {
            points = {{.x = 30.4, .y = 40.6}};
        } else if (name == u"brush_dot_20"_s) {
            points = {{.x = 50, .y = 50}};
        } else if (name == u"brush_160_soft"_s) {
            points = {{.x = 60, .y = 160}, {.x = 260, .y = 170}};
            side = 320;
        } else if (name == u"eraser_20_half"_s) {
            under = argb(0xFF3060C0U);
        }
        const Pen pen {.kind = static_cast<PenKind>(kind),
            .color = argb(color),
            .width = width,
            .hardness = hardness};
        const Bytes shown = painted(pen, points, side, under);
        const Bytes expected = fixture(name);
        QCOMPARE(shown.size(), expected.size());
        int biggest = 0;
        int beyond = 0;
        for (std::size_t at = 0; at < shown.size(); ++at) {
            const bool alpha = at % 4 == 3;
            const int mine = alpha ? shown[at] : shown[at] * shown[at | 3U] / 255;
            const int theirs = alpha ? expected[at] : expected[at] * expected[at | 3U] / 255;
            const int gap = std::abs(mine - theirs);
            biggest = std::max(biggest, gap);
            beyond += gap > 2 ? 1 : 0;
        }
        QVERIFY2(biggest <= worst, qPrintable(u"worst %1"_s.arg(biggest)));
        QVERIFY2(beyond <= off, qPrintable(u"%1 bytes off"_s.arg(beyond)));
    }

    void aPointWhereThePenAlreadyIsChangesNothing()
    {
        PenStroke stroke(
            {.kind = PenKind::Brush, .color = argb(0xFF000000U), .width = 10}, {.x = 5, .y = 5});
        QVERIFY(stroke.add({.x = 5, .y = 5}).isEmpty());
        QVERIFY(!stroke.add({.x = 9, .y = 5}).isEmpty());
    }

    void eachMoveReportsTheAreaItCanChange()
    {
        const Pen pen {
            .kind = PenKind::Brush, .color = argb(0xFF000000U), .width = 10, .hardness = 0.5};
        PenStroke stroke(pen, {.x = 50, .y = 50});
        static_cast<void>(stroke.add({.x = 60, .y = 50}));
        const PixelRect changed = stroke.add({.x = 70, .y = 52});
        // pintar o traço todo e só a área devolvida dá o mesmo fora do traço anterior
        RgbaImage whole(120, 120);
        RgbaImage part(120, 120);
        stroke.paint(whole, 0, 0, stroke.bounds());
        PenStroke before(pen, {.x = 50, .y = 50});
        static_cast<void>(before.add({.x = 60, .y = 50}));
        before.paint(part, 0, 0, before.bounds());
        RgbaImage fresh(120, 120);
        stroke.paint(fresh, 0, 0, changed);
        for (int y = 0; y < 120; ++y) {
            for (int x = 0; x < 120; ++x) {
                const bool inside =
                    changed.contains({.left = x, .top = y, .right = x + 1, .bottom = y + 1});
                const Rgba expected = inside ? fresh.pixel(x, y) : part.pixel(x, y);
                QCOMPARE(whole.pixel(x, y), expected);
            }
        }
    }

    void paintingOnlyTouchesTheAreaAsked()
    {
        RgbaImage image(60, 60);
        PenStroke stroke(
            {.kind = PenKind::Pencil, .color = argb(0xFF000000U), .width = 4}, {.x = 5, .y = 30});
        static_cast<void>(stroke.add({.x = 55, .y = 30}));
        stroke.paint(image, 0, 0, {.left = 0, .top = 0, .right = 30, .bottom = 60});
        QCOMPARE(image.pixel(20, 30).a, std::uint8_t {255});
        QCOMPARE(image.pixel(40, 30).a, std::uint8_t {0});
    }

    void aPictureThatStartsElsewhereIsPaintedInItsOwnPixels()
    {
        // a imagem guarda a parte da figura que começa em (100, 200)
        RgbaImage image(20, 20);
        PenStroke stroke({.kind = PenKind::Pencil, .color = argb(0xFFFF0000U), .width = 2},
            {.x = 110, .y = 210});
        stroke.paint(image, 100, 200, stroke.bounds());
        QCOMPARE(image.pixel(10, 10), argb(0xFFFF0000U));
        QCOMPARE(image.pixel(0, 0).a, std::uint8_t {0});
    }

    void lighterPressurePaintsThinnerAndFainter()
    {
        const Pen pen {.kind = PenKind::Brush, .color = argb(0xFF000000U), .width = 20};
        const auto alphaAt = [&pen](double pressure, int x, int y) {
            RgbaImage image(100, 60);
            PenStroke stroke(pen, {.x = 10, .y = 30}, pressure);
            static_cast<void>(stroke.add({.x = 90, .y = 30}, pressure));
            stroke.paint(image, 0, 0, stroke.bounds());
            return image.pixel(x, y).a;
        };
        QCOMPARE(alphaAt(1, 50, 30), std::uint8_t {255});
        QCOMPARE(alphaAt(0.5, 50, 30), std::uint8_t {128});
        // 7 px do meio: dentro da largura toda, fora da metade dela
        QCOMPARE(alphaAt(1, 50, 37), std::uint8_t {255});
        QCOMPARE(alphaAt(0.5, 50, 37), std::uint8_t {0});
    }

    void pressureChangesLittleByLittleBetweenTwoPoints()
    {
        RgbaImage image(100, 60);
        PenStroke stroke({.kind = PenKind::Brush, .color = argb(0xFF000000U), .width = 20},
            {.x = 10, .y = 30}, 0.2);
        static_cast<void>(stroke.add({.x = 90, .y = 30}, 1));
        stroke.paint(image, 0, 0, stroke.bounds());
        QVERIFY(image.pixel(20, 30).a < image.pixel(50, 30).a);
        QVERIFY(image.pixel(50, 30).a < image.pixel(85, 30).a);
        // o centro do pixel fica a 40,5 dos 80 px: pressão 0,605
        QCOMPARE(image.pixel(50, 30).a, std::uint8_t {154});
    }

    void fullPressurePaintsWhatTheMousePaints()
    {
        const Pen pen {
            .kind = PenKind::Brush, .color = argb(0xFF204060U), .width = 14, .hardness = 0.3};
        RgbaImage mouse(100, 100);
        RgbaImage tablet(100, 100);
        PenStroke byMouse(pen, wavy().front());
        PenStroke byTablet(pen, wavy().front(), 1);
        for (std::size_t at = 1; at < wavy().size(); ++at) {
            static_cast<void>(byMouse.add(wavy()[at]));
            static_cast<void>(byTablet.add(wavy()[at], 1));
        }
        byMouse.paint(mouse, 0, 0, byMouse.bounds());
        byTablet.paint(tablet, 0, 0, byTablet.bounds());
        QVERIFY(std::ranges::equal(mouse.bytes(), tablet.bytes()));
    }
};

QTEST_APPLESS_MAIN(PenStrokeTest)
#include "tst_pen_stroke.moc"
