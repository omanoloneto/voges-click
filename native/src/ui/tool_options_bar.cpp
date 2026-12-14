#include "ui/tool_options_bar.h"

#include "application/tool_settings.h"
#include "ui/picture_editor.h"

#include <QCheckBox>
#include <QEvent>
#include <QLabel>
#include <QSpinBox>

#include <cmath>

using namespace Qt::StringLiterals;

namespace click::ui {

ToolOptionsBar::ToolOptionsBar(PictureEditor &editor, QWidget *parent)
    : QToolBar(parent)
    , m_editor(editor)
    , m_sizeLabel(new QLabel(this))
    , m_size(new QSpinBox(this))
    , m_opacityLabel(new QLabel(this))
    , m_opacity(new QSpinBox(this))
    , m_hardnessLabel(new QLabel(this))
    , m_hardness(new QSpinBox(this))
    , m_toleranceLabel(new QLabel(this))
    , m_tolerance(new QSpinBox(this))
    , m_filled(new QCheckBox(this))
{
    setObjectName(u"toolOptions"_s);
    setMovable(false);
    m_size->setObjectName(u"toolSize"_s);
    m_size->setRange(static_cast<int>(application::ToolSettings::minSize),
        static_cast<int>(application::ToolSettings::maxSize));
    m_size->setSuffix(u" px"_s);
    m_opacity->setObjectName(u"toolOpacity"_s);
    m_opacity->setRange(1, 100);
    m_opacity->setSuffix(u" %"_s);
    m_hardness->setObjectName(u"toolHardness"_s);
    m_hardness->setRange(0, 100);
    m_hardness->setSuffix(u" %"_s);
    m_tolerance->setObjectName(u"toolTolerance"_s);
    m_tolerance->setRange(0, 255);
    for (QSpinBox *box : {m_size, m_opacity, m_hardness, m_tolerance}) {
        // o valor vale ao soltar a tecla, não a cada dígito
        box->setKeyboardTracking(false);
    }
    addWidget(m_sizeLabel);
    addWidget(m_size);
    addSeparator();
    addWidget(m_opacityLabel);
    addWidget(m_opacity);
    addSeparator();
    addWidget(m_hardnessLabel);
    addWidget(m_hardness);
    addSeparator();
    addWidget(m_toleranceLabel);
    addWidget(m_tolerance);
    addSeparator();
    m_filled->setObjectName(u"toolFilled"_s);
    addWidget(m_filled);

    const auto change = [this](const std::function<void(application::ToolSettings &)> &apply) {
        if (!m_refreshing) {
            m_editor.changeTools(apply);
        }
    };
    connect(m_size, &QSpinBox::valueChanged, this, [change](int size) {
        change([size](application::ToolSettings &tools) { tools.setSize(size); });
    });
    connect(m_opacity, &QSpinBox::valueChanged, this, [change](int percent) {
        change([percent](application::ToolSettings &tools) { tools.setOpacity(percent / 100.0); });
    });
    connect(m_hardness, &QSpinBox::valueChanged, this, [change](int percent) {
        change([percent](application::ToolSettings &tools) { tools.setHardness(percent / 100.0); });
    });
    connect(m_tolerance, &QSpinBox::valueChanged, this, [change](int tolerance) {
        change([tolerance](application::ToolSettings &tools) { tools.setTolerance(tolerance); });
    });
    connect(m_filled, &QCheckBox::toggled, this, [change](bool filled) {
        change([filled](application::ToolSettings &tools) { tools.setFilled(filled); });
    });
    connect(&m_editor, &PictureEditor::toolsChanged, this, &ToolOptionsBar::refresh);
    retranslate();
    refresh();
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
    m_sizeLabel->setText(tr("Size") + u' ');
    m_opacityLabel->setText(tr("Opacity") + u' ');
    m_hardnessLabel->setText(tr("Hardness") + u' ');
    m_toleranceLabel->setText(tr("Tolerance") + u' ');
    m_filled->setText(tr("Filled"));
}

void ToolOptionsBar::refresh()
{
    m_refreshing = true;
    const application::ToolSettings &tools = m_editor.tools();
    m_size->setValue(static_cast<int>(std::lround(tools.size())));
    m_opacity->setValue(static_cast<int>(std::lround(tools.opacity() * 100)));
    m_hardness->setValue(static_cast<int>(std::lround(tools.hardness() * 100)));
    m_tolerance->setValue(tools.tolerance());
    const application::Tool tool = tools.tool();
    m_filled->setChecked(tools.filled());
    const bool pen = tools.pen().has_value();
    const auto shape = application::shapeOf(tool);
    m_size->setEnabled(pen || shape.has_value());
    m_opacity->setEnabled(tool != application::Tool::Picker);
    // o lápis tem sempre a borda nítida
    m_hardness->setEnabled(pen && tool != application::Tool::Pencil);
    m_tolerance->setEnabled(tool == application::Tool::Fill);
    m_filled->setEnabled(shape.has_value() && shape != domain::ShapeKind::Line);
    m_refreshing = false;
}

} // namespace click::ui
