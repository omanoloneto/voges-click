#include "ui/color_panel.h"

#include "application/tool_settings.h"
#include "ui/picture_editor.h"
#include "ui/prompts.h"

#include <QColor>
#include <QEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QToolButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace click::ui {

namespace {

QColor qColorOf(domain::Rgba color)
{
    return {color.r, color.g, color.b};
}

QIcon swatchIcon(domain::Rgba color, int side)
{
    QPixmap pixmap(side, side);
    pixmap.fill(qColorOf(color));
    QPainter painter(&pixmap);
    painter.setPen(QColor(0, 0, 0, 90));
    painter.drawRect(0, 0, side - 1, side - 1);
    return {pixmap};
}

// Uma cor pronta: o clique esquerdo e o direito escolhem cores diferentes.
class Swatch final : public QToolButton {
public:
    Swatch(domain::Rgba color, std::function<void(bool background)> chosen, QWidget *parent)
        : QToolButton(parent)
        , m_chosen(std::move(chosen))
    {
        constexpr int side = 18;
        setIcon(swatchIcon(color, side));
        setIconSize({side, side});
        setAutoRaise(true);
        setToolTip(u"#%1%2%3"_s.arg(color.r, 2, 16, u'0')
                .arg(color.g, 2, 16, u'0')
                .arg(color.b, 2, 16, u'0')
                .toUpper());
    }

protected:
    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (rect().contains(event->position().toPoint())) {
            if (event->button() == Qt::LeftButton) {
                m_chosen(false);
            } else if (event->button() == Qt::RightButton) {
                m_chosen(true);
            }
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
    , m_hint(new QLabel(this))
{
    setObjectName(u"colorPanel"_s);
    setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetClosable);
    m_foreground->setObjectName(u"foregroundColor"_s);
    m_background->setObjectName(u"backgroundColor"_s);
    m_swap->setObjectName(u"swapColors"_s);
    m_swap->setText(u"⇄"_s);
    for (QToolButton *button : {m_foreground, m_background}) {
        button->setIconSize({28, 28});
        button->setAutoRaise(true);
    }
    m_swap->setAutoRaise(true);
    m_hint->setWordWrap(true);
    m_hint->setEnabled(false);

    auto *body = new QWidget(this);
    auto *column = new QVBoxLayout(body);
    column->setContentsMargins(6, 6, 6, 6);
    auto *pair = new QHBoxLayout;
    pair->addWidget(m_foreground);
    pair->addWidget(m_swap);
    pair->addWidget(m_background);
    pair->addStretch(1);
    column->addLayout(pair);
    auto *palette = new QGridLayout;
    palette->setSpacing(2);
    constexpr int perRow = 10;
    int index = 0;
    for (const domain::Rgba color : application::paletteColors) {
        auto *swatch = new Swatch(
            color,
            [this, color](bool background) {
                m_editor.changeTools([color, background](application::ToolSettings &tools) {
                    if (background) {
                        tools.setBackground(color);
                    } else {
                        tools.setForeground(color);
                    }
                });
            },
            this);
        swatch->setObjectName(u"swatch%1"_s.arg(index));
        palette->addWidget(swatch, index / perRow, index % perRow);
        ++index;
    }
    column->addLayout(palette);
    column->addWidget(m_hint);
    column->addStretch(1);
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
    }
    QDockWidget::changeEvent(event);
}

void ColorPanel::retranslate()
{
    setWindowTitle(tr("Colors"));
    m_foreground->setToolTip(tr("Foreground color"));
    m_background->setToolTip(tr("Background color"));
    m_swap->setToolTip(tr("Swap colors (X)"));
    m_hint->setText(tr("Click: foreground. Right click: background."));
}

void ColorPanel::refresh()
{
    const application::ToolSettings &tools = m_editor.tools();
    m_foreground->setIcon(swatchIcon(tools.foreground(), 28));
    m_background->setIcon(swatchIcon(tools.background(), 28));
}

void ColorPanel::chooseColor(bool background)
{
    const application::ToolSettings &tools = m_editor.tools();
    const auto chosen =
        m_prompts.askColor(this, background ? tools.background() : tools.foreground());
    if (!chosen.has_value()) {
        return;
    }
    const domain::Rgba color = *chosen;
    m_editor.changeTools([color, background](application::ToolSettings &settings) {
        if (background) {
            settings.setBackground(color);
        } else {
            settings.setForeground(color);
        }
    });
}

} // namespace click::ui
