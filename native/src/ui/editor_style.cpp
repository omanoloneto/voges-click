#include "ui/editor_style.h"

#include "ui/tool_icons.h"

#include <QApplication>
#include <QDockWidget>
#include <QHBoxLayout>
#include <QLabel>
#include <QPalette>
#include <QStyleHints>
#include <QToolButton>

using namespace Qt::StringLiterals;

namespace click::ui {

EditorColors editorColors()
{
    if (QApplication::palette().color(QPalette::Window).lightness() < 128) {
        return {.panel = {38, 39, 44},
            .canvas = {25, 26, 29},
            .well = {29, 30, 34},
            .control = {51, 52, 59},
            .edge = {63, 64, 72},
            .hover = {58, 59, 67},
            .text = {242, 242, 246},
            .secondary = {186, 187, 199},
            .accent = {187, 162, 255},
            .selected = {69, 56, 104}};
    }
    return {.panel = {250, 250, 252},
        .canvas = {215, 217, 222},
        .well = {235, 236, 241},
        .control = {255, 255, 255},
        .edge = {216, 217, 225},
        .hover = {231, 232, 239},
        .text = {37, 38, 48},
        .secondary = {87, 89, 105},
        .accent = {103, 65, 193},
        .selected = {233, 225, 253}};
}

QString editorStyleSheet(const EditorColors &colors)
{
    return uR"(
        QWidget#canvas { background: @canvas; }
        QMainWindow#mainWindow { background: @panel; }
        QMainWindow::separator { background: @edge; width: 1px; height: 1px; }
        QMainWindow::separator:hover { background: @accent; }
        QToolBar, QDockWidget, QStatusBar { border: none; background: @panel; color: @text; }
        QToolBar QLabel, QDockWidget QLabel, QStatusBar QLabel { color: @secondary; }
        QToolBar QToolButton, QDockWidget QToolButton, QStatusBar QToolButton {
            border: 1px solid transparent; background: transparent; border-radius: 6px;
            padding: 4px; color: @text;
        }
        QToolButton:enabled:hover { background: @hover; }
        QToolButton:enabled:pressed { background: @edge; }
        QToolButton:focus { border-color: @accent; }
        QToolBar#toolOptions { padding: 6px; spacing: 3px; border-bottom: 1px solid @edge; }
        QToolBar#toolOptions::separator { background: @edge; width: 1px; margin: 4px 3px; }
        QLabel#currentToolIcon { padding: 0px 4px 0px 8px; }
        QLabel#currentTool { color: @text; font-weight: 600; padding-right: 12px; }
        QToolBar#toolOptions QToolButton { padding: 5px; }
        QToolBar#toolOptions QSpinBox { min-height: 26px; }
        QComboBox#layerBlend { min-height: 27px; }
        QToolBar#toolBar { border-right: 1px solid @edge; padding: 7px; spacing: 2px; }
        QToolBar#toolBar QToolButton { padding: 4px 5px; }
        QToolBar#toolBar QToolButton[startGroup="true"] { margin-top: 7px; }
        QToolBar#toolBar QToolButton:checked {
            background: @selected; border-color: @accent;
        }
        QTabBar#pictureTabs { background: @well; }
        QTabBar#pictureTabs::tab {
            background: @well; color: @secondary; padding: 8px 12px;
            border-right: 1px solid @edge; border-top: 2px solid transparent; min-width: 90px;
        }
        QTabBar#pictureTabs::tab:hover { background: @hover; color: @text; }
        QTabBar#pictureTabs::tab:selected {
            background: @panel; color: @text; border-top-color: @accent;
        }
        QWidget#panelHeader { background: @panel; }
        QLabel#panelName { font-weight: 600; color: @text; }
        QToolButton#closePanel { padding: 3px; }
        QToolButton[swatch="true"] { padding: 0; }
        QToolButton[swatch="true"]:checked, QToolButton[swatch="true"]:hover {
            border-color: @accent;
        }
        QToolButton[colorField="true"] {
            background: @control; border: 1px solid @edge; border-radius: 6px; padding: 5px;
            font-size: 12px;
        }
        QToolButton[colorField="true"]:hover, QToolButton[colorField="true"]:focus {
            border-color: @accent;
        }
        QSlider#layerOpacity::groove:horizontal { background: @edge; height: 4px; border-radius: 2px; }
        QSlider#layerOpacity::sub-page:horizontal { background: @accent; border-radius: 2px; }
        QSlider#layerOpacity::handle:horizontal {
            width: 12px; margin: -5px 0; border: 1px solid @accent; border-radius: 7px;
            background: @control;
        }
        QSlider#layerOpacity::handle:horizontal:hover, QSlider#layerOpacity::handle:horizontal:focus {
            background: @accent;
        }
        QListWidget#layerList { background: @panel; border: none; border-top: 1px solid @edge; }
        QToolBar#layerButtons { border-top: 1px solid @edge; padding: 7px; spacing: 11px; }
        QToolBar#layerButtons QToolButton { padding: 5px; }
        QStatusBar { border-top: 1px solid @edge; padding: 0px 8px; }
        QStatusBar::item { border: none; }
        QStatusBar QToolButton { padding: 2px; }
    )"_s.replace(u"@panel"_s, colors.panel.name())
        .replace(u"@canvas"_s, colors.canvas.name())
        .replace(u"@well"_s, colors.well.name())
        .replace(u"@control"_s, colors.control.name())
        .replace(u"@edge"_s, colors.edge.name())
        .replace(u"@hover"_s, colors.hover.name())
        .replace(u"@text"_s, colors.text.name())
        .replace(u"@secondary"_s, colors.secondary.name())
        .replace(u"@accent"_s, colors.accent.name())
        .replace(u"@selected"_s, colors.selected.name());
}

void setPanelHeader(QDockWidget &panel)
{
    auto *header = new QWidget(&panel);
    header->setObjectName(u"panelHeader"_s);
    auto *row = new QHBoxLayout(header);
    row->setContentsMargins(14, 6, 9, 5);
    auto *name = new QLabel(panel.windowTitle(), header);
    name->setObjectName(u"panelName"_s);
    name->setAttribute(Qt::WA_TransparentForMouseEvents);
    QObject::connect(&panel, &QDockWidget::windowTitleChanged, name, &QLabel::setText);
    auto *close = new QToolButton(header);
    close->setObjectName(u"closePanel"_s);
    close->setIconSize({16, 16});
    close->setIcon(editorIcon(Symbol::Close));
    QObject::connect(&panel, &QDockWidget::windowTitleChanged, close, [close] {
        close->setToolTip(QCoreApplication::translate("Panels", "Close panel"));
        close->setAccessibleName(close->toolTip());
    });
    QObject::connect(
        QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, close,
        [close] { close->setIcon(editorIcon(Symbol::Close)); }, Qt::QueuedConnection);
    QObject::connect(close, &QToolButton::clicked, &panel, &QWidget::close);
    row->addWidget(name);
    row->addStretch();
    row->addWidget(close);
    panel.setTitleBarWidget(header);
}

} // namespace click::ui
