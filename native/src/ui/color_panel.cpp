#include "ui/color_panel.h"

#include "application/tool_settings.h"
#include "ui/editor_style.h"
#include "ui/picture_editor.h"
#include "ui/prompts.h"
#include "ui/tool_icons.h"

#include <QColor>
#include <QEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QToolButton>
#include <QVBoxLayout>

#include <functional>
#include <utility>

using namespace Qt::StringLiterals;

namespace click::ui {

namespace {

QColor qColorOf(domain::Rgba color)
{
    return {color.r, color.g, color.b};
}

QIcon swatchIcon(QColor color)
{
    QPixmap sample(44, 44);
    sample.fill(Qt::transparent);
    QPainter painter(&sample);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(color);
    painter.setPen(
        QPen(color.lightness() < 128 ? QColor(255, 255, 255, 60) : QColor(0, 0, 0, 42), 2));
    painter.drawRoundedRect(QRectF(1, 1, 42, 42), 8, 8);
    painter.end();
    sample.setDevicePixelRatio(2);
    return {sample};
}

void showColor(QToolButton &button, domain::Rgba color)
{
    const QColor paint = qColorOf(color);
    const QString hex = paint.name().toUpper();
    if (button.text() != hex) {
        button.setIcon(swatchIcon(paint));
        button.setText(hex);
    }
}

// Além do clique e do teclado, o botão direito escolhe a cor de fundo.
class Swatch final : public QToolButton {
public:
    Swatch(domain::Rgba color, std::function<void(bool background)> chosen, QWidget *parent)
        : QToolButton(parent)
        , m_chosen(std::move(chosen))
    {
        showColor(*this, color);
        setProperty("swatch", true);
        setToolTip(text());
        setIconSize({21, 21});
        setFixedSize(26, 26);
        setCheckable(true);
        connect(this, &QToolButton::clicked, this, [this] { m_chosen(false); });
    }

protected:
    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::RightButton && rect().contains(event->position().toPoint())) {
            m_chosen(true);
            return;
        }
        QToolButton::mouseReleaseEvent(event);
    }

private:
    std::function<void(bool background)> m_chosen;
};

} // namespace

ColorPanel::ColorPanel(PictureEditor &editor, Prompts &prompts, QWidget *parent)
    : QDockWidget(parent)
    , m_editor(editor)
    , m_prompts(prompts)
    , m_foreground(new QToolButton(this))
    , m_background(new QToolButton(this))
    , m_swap(new QToolButton(this))
{
    setObjectName(u"colorPanel"_s);
    setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetClosable);
    setPanelHeader(*this);
    m_foreground->setObjectName(u"foregroundColor"_s);
    m_background->setObjectName(u"backgroundColor"_s);
    m_swap->setObjectName(u"swapColors"_s);
    m_swap->setIconSize({18, 18});
    m_swap->setIcon(editorIcon(Symbol::Swap));
    for (QToolButton *button : {m_foreground, m_background}) {
        button->setProperty("colorField", true);
        button->setIconSize({22, 22});
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    auto *body = new QWidget(this);
    body->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto *column = new QVBoxLayout(body);
    column->setContentsMargins(12, 3, 12, 13);
    column->setSpacing(10);
    auto *pair = new QHBoxLayout;
    pair->setContentsMargins(2, 0, 2, 0);
    pair->setSpacing(5);
    pair->addWidget(m_foreground, 1);
    pair->addWidget(m_swap);
    pair->addWidget(m_background, 1);
    column->addLayout(pair);
    auto *palette = new QGridLayout;
    palette->setSpacing(0);
    constexpr int perRow = 10;
    int index = 0;
    for (const domain::Rgba color : application::paletteColors) {
        auto *swatch = new Swatch(
            color, [this, color](bool background) { setColor(color, background); }, body);
        swatch->setObjectName(u"swatch%1"_s.arg(index));
        m_swatches.push_back(swatch);
        palette->addWidget(swatch, index / perRow, index % perRow, Qt::AlignCenter);
        ++index;
    }
    column->addLayout(palette);
    setWidget(body);

    connect(m_foreground, &QToolButton::clicked, this, [this] { chooseColor(false); });
    connect(m_background, &QToolButton::clicked, this, [this] { chooseColor(true); });
    connect(m_swap, &QToolButton::clicked, this, [this] {
        m_editor.changeTools([](application::ToolSettings &tools) { tools.swapColors(); });
    });
    connect(&m_editor, &PictureEditor::toolsChanged, this, &ColorPanel::refresh);
    retranslate();
    refresh();
}

void ColorPanel::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange) {
        retranslate();
    } else if (event->type() == QEvent::PaletteChange) {
        m_swap->setIcon(editorIcon(Symbol::Swap));
    }
    QDockWidget::changeEvent(event);
}

void ColorPanel::retranslate()
{
    setWindowTitle(tr("Colors"));
    m_foreground->setToolTip(tr("Foreground color"));
    m_background->setToolTip(tr("Background color"));
    m_swap->setToolTip(tr("Swap colors (X)"));
    m_foreground->setAccessibleName(m_foreground->toolTip());
    m_background->setAccessibleName(m_background->toolTip());
    m_swap->setAccessibleName(m_swap->toolTip());
    for (QToolButton *swatch : m_swatches) {
        swatch->setStatusTip(tr("Click: foreground. Right click: background."));
    }
}

void ColorPanel::refresh()
{
    const application::ToolSettings &tools = m_editor.tools();
    showColor(*m_foreground, tools.foreground());
    showColor(*m_background, tools.background());
    for (QToolButton *swatch : m_swatches) {
        swatch->setChecked(swatch->text() == m_foreground->text());
    }
}

void ColorPanel::chooseColor(bool background)
{
    const application::ToolSettings &tools = m_editor.tools();
    const auto chosen =
        m_prompts.askColor(this, background ? tools.background() : tools.foreground());
    if (chosen.has_value()) {
        setColor(*chosen, background);
    }
}

void ColorPanel::setColor(domain::Rgba color, bool background)
{
    m_editor.changeTools([color, background](application::ToolSettings &settings) {
        if (background) {
            settings.setBackground(color);
        } else {
            settings.setForeground(color);
        }
    });
}

} // namespace click::ui
