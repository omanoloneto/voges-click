#include "ui/tool_options_bar.h"

#include "application/tool_settings.h"
#include "ui/picture_editor.h"

#include <QAction>
#include <QCheckBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QSpinBox>

#include <cmath>

using namespace Qt::StringLiterals;

namespace click::ui {

void ToolOptionsBar::Field::setAvailable(bool available) const
{
    value->setEnabled(available);
    group->setVisible(available);
}

ToolOptionsBar::Field ToolOptionsBar::addField(
    const QString &name, int minimum, int maximum, const QString &suffix)
{
    // O rótulo acompanha o campo mesmo quando a barra encolhe.
    auto *pair = new QWidget(this);
    auto *row = new QHBoxLayout(pair);
    row->setContentsMargins(8, 0, 8, 0);
    row->setSpacing(7);
    auto *label = new QLabel(pair);
    auto *value = new QSpinBox(pair);
    value->setObjectName(name);
    value->setRange(minimum, maximum);
    value->setSuffix(suffix);
    value->setAlignment(Qt::AlignCenter);
    value->setMinimumWidth(value->sizeHint().width() + 12);
    value->setKeyboardTracking(false);
    label->setBuddy(value);
    row->addWidget(label);
    row->addWidget(value);
    return {.label = label, .value = value, .group = addWidget(pair)};
}

ToolOptionsBar::ToolOptionsBar(PictureEditor &editor, QWidget *parent)
    : QToolBar(parent)
    , m_editor(editor)
    , m_icon(new QLabel(this))
    , m_name(new QLabel(this))
    , m_size(addField(u"toolSize"_s, static_cast<int>(application::ToolSettings::minSize),
          static_cast<int>(application::ToolSettings::maxSize), u" px"_s))
    , m_opacity(addField(u"toolOpacity"_s, 1, 100, u"%"_s))
    , m_hardness(addField(u"toolHardness"_s, 0, 100, u"%"_s))
    , m_tolerance(addField(u"toolTolerance"_s, 0, 255, {}))
    , m_separator(insertSeparator(m_size.group))
    , m_filled(new QCheckBox(this))
    , m_fillOption(addWidget(m_filled))
{
    setObjectName(u"toolOptions"_s);
    setMovable(false);
    setIconSize({20, 20});
    m_icon->setObjectName(u"currentToolIcon"_s);
    m_icon->setAlignment(Qt::AlignCenter);
    m_name->setObjectName(u"currentTool"_s);
    m_name->setTextFormat(Qt::PlainText);
    insertWidget(m_separator, m_icon);
    insertWidget(m_separator, m_name);
    m_filled->setObjectName(u"toolFilled"_s);

    const auto change = [this](const std::function<void(application::ToolSettings &)> &apply) {
        if (!m_refreshing) {
            m_editor.changeTools(apply);
        }
    };
    connect(m_size.value, &QSpinBox::valueChanged, this, [change](int size) {
        change([size](application::ToolSettings &tools) { tools.setSize(size); });
    });
    connect(m_opacity.value, &QSpinBox::valueChanged, this, [change](int percent) {
        change([percent](application::ToolSettings &tools) { tools.setOpacity(percent / 100.0); });
    });
    connect(m_hardness.value, &QSpinBox::valueChanged, this, [change](int percent) {
        change([percent](application::ToolSettings &tools) { tools.setHardness(percent / 100.0); });
    });
    connect(m_tolerance.value, &QSpinBox::valueChanged, this, [change](int tolerance) {
        change([tolerance](application::ToolSettings &tools) { tools.setTolerance(tolerance); });
    });
    connect(m_filled, &QCheckBox::toggled, this, [change](bool filled) {
        change([filled](application::ToolSettings &tools) { tools.setFilled(filled); });
    });
    connect(&m_editor, &PictureEditor::toolsChanged, this, &ToolOptionsBar::refresh);
    retranslate();
    refresh();
}

void ToolOptionsBar::showTool(const QAction &action)
{
    m_name->setText(action.iconText());
    m_icon->setPixmap(action.icon().pixmap(22));
    m_name->setToolTip(action.toolTip());
}

void ToolOptionsBar::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange) {
        retranslate();
    }
    QToolBar::changeEvent(event);
}

void ToolOptionsBar::retranslate()
{
    setWindowTitle(tr("Tool options"));
    m_size.label->setText(tr("Size"));
    m_opacity.label->setText(tr("Opacity"));
    m_hardness.label->setText(tr("Hardness"));
    m_tolerance.label->setText(tr("Tolerance"));
    m_filled->setText(tr("Filled"));
}

void ToolOptionsBar::refresh()
{
    m_refreshing = true;
    const application::ToolSettings &tools = m_editor.tools();
    m_size.value->setValue(static_cast<int>(std::lround(tools.size())));
    m_opacity.value->setValue(static_cast<int>(std::lround(tools.opacity() * 100)));
    m_hardness.value->setValue(static_cast<int>(std::lround(tools.hardness() * 100)));
    m_tolerance.value->setValue(tools.tolerance());
    const application::Tool tool = tools.tool();
    m_filled->setChecked(tools.filled());
    const bool pen = tools.pen().has_value();
    const auto shape = application::shapeOf(tool);
    const bool hasSize = pen || shape.has_value();
    const bool paints = tools.usesOpacity();
    m_separator->setVisible(paints);
    m_size.setAvailable(hasSize);
    m_opacity.setAvailable(paints);
    // o lápis tem sempre a borda nítida
    m_hardness.setAvailable(pen && tool != application::Tool::Pencil);
    m_tolerance.setAvailable(tool == application::Tool::Fill);
    m_fillOption->setVisible(shape.has_value() && shape != domain::ShapeKind::Line);
    m_refreshing = false;
}

} // namespace click::ui
