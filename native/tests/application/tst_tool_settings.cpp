#include "application/tool_settings.h"

#include <QTest>

using namespace click::application;
using namespace click::domain;

namespace {

constexpr Rgba black {.r = 0, .g = 0, .b = 0, .a = 255};
constexpr Rgba white {.r = 255, .g = 255, .b = 255, .a = 255};

} // namespace

class ToolSettingsTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void startsAsTheBrushOf1x()
    {
        const ToolSettings tools;
        QCOMPARE(tools.tool(), Tool::Brush);
        QCOMPARE(tools.size(), 12.0);
        QCOMPARE(tools.hardness(), 0.8);
        QCOMPARE(tools.foreground(), black);
        QCOMPARE(tools.background(), white);
    }

    void thePenPaintsTheForegroundAsStrongAsTheOpacity()
    {
        ToolSettings tools;
        tools.setForeground({.r = 10, .g = 20, .b = 30, .a = 255});
        tools.setOpacity(0.5);
        const auto pen = tools.pen();
        QVERIFY(pen.has_value());
        QCOMPARE(pen->kind, PenKind::Brush);
        QCOMPARE(pen->color, (Rgba {.r = 10, .g = 20, .b = 30, .a = 128}));
        QCOMPARE(pen->width, 12.0);
    }

    void eachToolHasItsPenAndThePickerNone()
    {
        ToolSettings tools;
        tools.setTool(Tool::Pencil);
        QCOMPARE(tools.pen()->kind, PenKind::Pencil);
        tools.setTool(Tool::Eraser);
        QCOMPARE(tools.pen()->kind, PenKind::Eraser);
        tools.setTool(Tool::Picker);
        QCOMPARE(tools.pen(), std::nullopt);
        tools.setTool(Tool::Fill);
        QCOMPARE(tools.pen(), std::nullopt);
    }

    void colorsAreAlwaysOpaque()
    {
        ToolSettings tools;
        tools.setForeground({.r = 1, .g = 2, .b = 3, .a = 0});
        QCOMPARE(tools.foreground().a, std::uint8_t {255});
    }

    void onlyPaintingToolsHaveTheirOwnOpacity()
    {
        ToolSettings tools;
        for (const auto tool : toolOrder) {
            tools.setTool(tool);
            const bool paints = tool == Tool::Brush || tool == Tool::Pencil || tool == Tool::Eraser
                || tool == Tool::Gradient || tool == Tool::Fill || tool == Tool::Line
                || tool == Tool::Rectangle || tool == Tool::Ellipse;
            QCOMPARE(tools.usesOpacity(), paints);
            QCOMPARE(tools.picksWithAlt(), paints && tool != Tool::Eraser);
        }
    }

    void colorsSwapAndReset()
    {
        ToolSettings tools;
        tools.setForeground({.r = 9, .g = 9, .b = 9, .a = 255});
        tools.swapColors();
        QCOMPARE(tools.foreground(), white);
        QCOMPARE(tools.background(), (Rgba {.r = 9, .g = 9, .b = 9, .a = 255}));
        tools.resetColors();
        QCOMPARE(tools.foreground(), black);
        QCOMPARE(tools.background(), white);
    }

    void sizesStepByFifteenPercentAndStayInRange()
    {
        ToolSettings tools;
        tools.stepSize(1);
        QCOMPARE(tools.size(), 14.0);
        tools.setSize(100);
        tools.stepSize(-1);
        QCOMPARE(tools.size(), 85.0);
        tools.setSize(3);
        tools.stepSize(-1);
        QCOMPARE(tools.size(), 2.0);
        tools.setSize(5000);
        QCOMPARE(tools.size(), ToolSettings::maxSize);
        tools.setSize(0);
        QCOMPARE(tools.size(), ToolSettings::minSize);
    }

    void hardnessStepsByQuartersAndOpacityNeverReachesZero()
    {
        ToolSettings tools;
        tools.stepHardness(-1);
        QCOMPARE(tools.hardness(), 0.55);
        tools.stepHardness(1);
        tools.stepHardness(1);
        tools.stepHardness(1);
        QCOMPARE(tools.hardness(), 1.0);
        tools.setOpacity(0);
        QCOMPARE(tools.opacity(), ToolSettings::minOpacity);
    }

    void toolsThatShareALetterTakeTurns()
    {
        QCOMPARE(toolForKey('B', Tool::Eraser), std::optional {Tool::Brush});
        QCOMPARE(toolForKey('B', Tool::Brush), std::optional {Tool::Pencil});
        QCOMPARE(toolForKey('B', Tool::Pencil), std::optional {Tool::Brush});
        QCOMPARE(toolForKey('U', Tool::Rectangle), std::optional {Tool::Ellipse});
        QCOMPARE(toolForKey('U', Tool::Ellipse), std::optional {Tool::Line});
        QCOMPARE(toolForKey('G', Tool::Brush), std::optional {Tool::Fill});
        QCOMPARE(toolForKey('Q', Tool::Brush), std::nullopt);
    }

    void onlyTheShapeToolsHaveAShape()
    {
        QCOMPARE(shapeOf(Tool::Ellipse), std::optional {ShapeKind::Ellipse});
        QCOMPARE(shapeOf(Tool::Gradient), std::nullopt);
    }

    void toleranceStartsAs1xAndStaysInAByte()
    {
        ToolSettings tools;
        QCOMPARE(tools.tolerance(), 32);
        tools.setTolerance(300);
        QCOMPARE(tools.tolerance(), 255);
        tools.setTolerance(-4);
        QCOMPARE(tools.tolerance(), 0);
    }
};

QTEST_GUILESS_MAIN(ToolSettingsTest)
#include "tst_tool_settings.moc"
