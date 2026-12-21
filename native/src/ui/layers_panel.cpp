#include "ui/layers_panel.h"

#include "application/layer_commands.h"
#include "domain/blend_mode.h"
#include "ui/editor_style.h"
#include "ui/layer_delegate.h"
#include "ui/picture_editor.h"

#include <QComboBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QSlider>
#include <QToolBar>
#include <QVBoxLayout>

#include <cmath>
#include <ranges>
#include <string>
#include <utility>

using namespace Qt::StringLiterals;

namespace click::ui {

namespace {

constexpr int idRole = Qt::UserRole;

QString nameOf(domain::BlendMode mode)
{
    switch (mode) {
    case domain::BlendMode::Normal:
        return LayersPanel::tr("Normal");
    case domain::BlendMode::Darken:
        return LayersPanel::tr("Darken");
    case domain::BlendMode::Multiply:
        return LayersPanel::tr("Multiply");
    case domain::BlendMode::ColorBurn:
        return LayersPanel::tr("Color burn");
    case domain::BlendMode::Lighten:
        return LayersPanel::tr("Lighten");
    case domain::BlendMode::Screen:
        return LayersPanel::tr("Screen");
    case domain::BlendMode::ColorDodge:
        return LayersPanel::tr("Color dodge");
    case domain::BlendMode::LinearDodge:
        return LayersPanel::tr("Linear dodge (add)");
    case domain::BlendMode::Overlay:
        return LayersPanel::tr("Overlay");
    case domain::BlendMode::SoftLight:
        return LayersPanel::tr("Soft light");
    case domain::BlendMode::HardLight:
        return LayersPanel::tr("Hard light");
    case domain::BlendMode::Difference:
        return LayersPanel::tr("Difference");
    case domain::BlendMode::Exclusion:
        return LayersPanel::tr("Exclusion");
    case domain::BlendMode::Hue:
        return LayersPanel::tr("Hue");
    case domain::BlendMode::Saturation:
        return LayersPanel::tr("Saturation");
    case domain::BlendMode::Color:
        return LayersPanel::tr("Color");
    case domain::BlendMode::Luminosity:
        return LayersPanel::tr("Luminosity");
    }
    return {};
}

} // namespace

LayersPanel::LayersPanel(PictureEditor &editor, QWidget *parent)
    : QDockWidget(parent)
    , m_editor(editor)
    , m_list(new QListWidget(this))
    , m_opacityLabel(new QLabel(this))
    , m_opacity(new QSlider(Qt::Horizontal, this))
    , m_opacityValue(new QLabel(this))
    , m_blend(new QComboBox(this))
    , m_buttons(new QToolBar(this))
{
    setObjectName(u"layersPanel"_s);
    setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetClosable);
    setPanelHeader(*this);
    m_list->setObjectName(u"layerList"_s);
    m_list->setItemDelegate(new LayerDelegate(editor, m_list));
    m_list->setUniformItemSizes(true);
    m_list->setMouseTracking(true);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setDragDropMode(QAbstractItemView::InternalMove);
    m_list->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    m_opacity->setObjectName(u"layerOpacity"_s);
    m_opacity->setRange(0, 100);
    m_opacityLabel->setBuddy(m_opacity);
    m_opacityValue->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_opacityValue->setMinimumWidth(m_opacityValue->fontMetrics().horizontalAdvance(u"100%"_s));
    m_blend->setObjectName(u"layerBlend"_s);
    for (const domain::BlendMode mode : domain::blendModes) {
        m_blend->addItem(QString(), static_cast<int>(mode));
    }
    m_buttons->setObjectName(u"layerButtons"_s);
    m_buttons->setIconSize({19, 19});

    auto *body = new QWidget(this);
    auto *opacity = new QHBoxLayout;
    opacity->setSpacing(10);
    opacity->addWidget(m_opacityLabel);
    opacity->addWidget(m_opacity, 1);
    opacity->addWidget(m_opacityValue);
    auto *form = new QVBoxLayout;
    form->setContentsMargins(14, 3, 14, 12);
    form->setSpacing(10);
    form->addWidget(m_blend);
    form->addLayout(opacity);
    auto *column = new QVBoxLayout(body);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    column->addLayout(form);
    column->addWidget(m_list, 1);
    column->addWidget(m_buttons);
    setWidget(body);

    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
        if (!m_refreshing && row >= 0) {
            m_editor.setActiveLayer(m_list->item(row)->data(idRole).toInt());
        }
    });
    connect(m_list, &QListWidget::itemChanged, this, &LayersPanel::itemChanged);
    connect(m_list->model(), &QAbstractItemModel::rowsMoved, this,
        [this](const QModelIndex &, int start, int, const QModelIndex &, int destination) {
            // destination é a linha antes da qual a camada foi posta, contada antes de ela sair
            rowMoved(start, destination > start ? destination - 1 : destination);
        });
    connect(m_opacity, &QSlider::valueChanged, this, [this](int percent) {
        if (!m_refreshing) {
            m_editor.setActiveLayerOpacity(percent / 100.0);
        }
    });
    connect(m_blend, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (m_refreshing || index < 0) {
            return;
        }
        const auto mode = static_cast<domain::BlendMode>(m_blend->itemData(index).toInt());
        m_editor.apply([mode](application::PictureHistory &history) {
            return application::setActiveLayerBlend(history, mode);
        });
    });
    connect(&m_editor, &PictureEditor::historyChanged, this, &LayersPanel::refresh);

    retranslate();
    refresh();
}

void LayersPanel::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange) {
        retranslate();
    }
    QDockWidget::changeEvent(event);
}

void LayersPanel::retranslate()
{
    setWindowTitle(tr("Layers"));
    m_opacityLabel->setText(tr("Opacity"));
    m_blend->setToolTip(tr("Blend mode"));
    m_blend->setAccessibleName(m_blend->toolTip());
    for (int index = 0; index < m_blend->count(); ++index) {
        m_blend->setItemText(
            index, nameOf(static_cast<domain::BlendMode>(m_blend->itemData(index).toInt())));
    }
}

std::size_t LayersPanel::stackIndexOf(int row) const
{
    return static_cast<std::size_t>(m_list->count() - 1 - row);
}

void LayersPanel::refresh()
{
    m_refreshing = true;
    const application::PictureHistory &history = m_editor.history();
    const auto &layers = history.picture().layers();
    const auto count = static_cast<int>(layers.size());
    // a mesma pilha só muda os itens no lugar: refazer a lista atrapalharia o clique em andamento
    bool same = m_list->count() == count;
    for (int row = 0; same && row < count; ++row) {
        same = m_list->item(row)->data(idRole).toInt() == layers[stackIndexOf(row)].id;
    }
    if (!same) {
        m_list->clear();
        // a de cima primeiro, como a figura mostra
        for (const domain::Layer &layer : std::views::reverse(layers)) {
            auto *item = new QListWidgetItem(m_list);
            item->setData(idRole, layer.id);
            item->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsEditable
                | Qt::ItemIsUserCheckable | Qt::ItemIsDragEnabled);
        }
    }
    for (int row = 0; row < count; ++row) {
        const domain::Layer &layer = layers[stackIndexOf(row)];
        QListWidgetItem *item = m_list->item(row);
        item->setText(QString::fromStdString(layer.name));
        item->setCheckState(layer.visible ? Qt::Checked : Qt::Unchecked);
    }
    m_list->setCurrentRow(count - 1 - static_cast<int>(history.activeLayerIndex()));
    const domain::Layer &active = history.activeLayer();
    m_opacity->setValue(static_cast<int>(std::lround(active.opacity * 100)));
    m_opacityValue->setText(tr("%1%").arg(m_opacity->value()));
    m_blend->setCurrentIndex(m_blend->findData(static_cast<int>(active.blend)));
    // Uma pincelada muda a miniatura sem tocar no nome nem na visibilidade da camada.
    m_list->viewport()->update();
    m_refreshing = false;
}

void LayersPanel::itemChanged(QListWidgetItem *item)
{
    if (m_refreshing) {
        return;
    }
    const int id = item->data(idRole).toInt();
    const bool visible = item->checkState() == Qt::Checked;
    std::string name = item->text().toStdString();
    // a lista ainda está terminando a edição: refazê-la agora apagaria o item na mão dela
    QMetaObject::invokeMethod(
        this,
        [this, id, visible, name = std::move(name)] {
            m_editor.apply([id, visible, &name](application::PictureHistory &history) {
                const bool shown = application::setLayerVisible(history, id, visible);
                const bool renamed = application::renameLayer(history, id, name);
                return shown || renamed;
            });
            // um nome vazio volta ao de antes
            refresh();
        },
        Qt::QueuedConnection);
}

void LayersPanel::rowMoved(int from, int to)
{
    if (m_refreshing) {
        return;
    }
    const std::size_t fromIndex = stackIndexOf(from);
    const std::size_t toIndex = stackIndexOf(to);
    // a lista ainda está terminando de soltar a camada arrastada
    QMetaObject::invokeMethod(
        this,
        [this, fromIndex, toIndex] {
            m_editor.apply([fromIndex, toIndex](application::PictureHistory &history) {
                return application::moveLayer(history, fromIndex, toIndex);
            });
        },
        Qt::QueuedConnection);
}

} // namespace click::ui
