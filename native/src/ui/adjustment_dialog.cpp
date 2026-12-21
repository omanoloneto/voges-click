#include "ui/adjustment_dialog.h"

#include "ui/canvas_view.h"
#include "ui/picture_editor.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QProgressBar>
#include <QPromise>
#include <QPushButton>
#include <QScreen>
#include <QSizePolicy>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

namespace click::ui {

AdjustmentDialog::AdjustmentDialog(Kind kind, CanvasView &canvas, PictureEditor &editor,
    application::Workers &workers, QWidget *parent)
    : QDialog(parent)
    , m_kind(kind)
    , m_canvas(canvas)
    , m_editor(editor)
    , m_workers(workers)
    , m_adjustment(editor.beginAdjustment())
    , m_progress(new QProgressBar(this))
    , m_rendering(new QFutureWatcher<Rendered>(this))
{
    setObjectName(u"adjustmentDialog"_s);
    setModal(true);
    setMinimumWidth(216);
    auto *column = new QVBoxLayout(this);
    column->setContentsMargins(14, 12, 14, 12);
    column->setSpacing(7);
    switch (kind) {
    case Kind::BrightnessContrast:
        setWindowTitle(tr("Brightness and contrast"));
        m_first = slider(*column, u"brightness"_s, tr("Brightness"), 100);
        m_second = slider(*column, u"contrast"_s, tr("Contrast"), 100);
        break;
    case Kind::HueSaturation:
        setWindowTitle(tr("Hue and saturation"));
        m_first = slider(*column, u"hue"_s, tr("Hue"), 180);
        m_second = slider(*column, u"saturation"_s, tr("Saturation"), 100);
        break;
    case Kind::Invert:
        setWindowTitle(tr("Invert colors"));
        break;
    case Kind::Grayscale:
        setWindowTitle(tr("Grayscale"));
        break;
    }
    m_progress->setRange(0, 0);
    m_progress->setTextVisible(false);
    m_progress->setFixedHeight(5);
    QSizePolicy progressSize = m_progress->sizePolicy();
    progressSize.setRetainSizeWhenHidden(true);
    m_progress->setSizePolicy(progressSize);
    column->addWidget(m_progress);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancel"));
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    if (m_first != nullptr) {
        m_apply = buttons->addButton(QDialogButtonBox::Apply);
        m_apply->setText(tr("Apply"));
        m_apply->setDefault(true);
        connect(m_apply, &QPushButton::clicked, this, &QDialog::accept);
        m_progress->hide();
    }
    column->addWidget(buttons);
    connect(m_rendering, &QFutureWatcher<Rendered>::finished, this, &AdjustmentDialog::ready);
    connect(this, &QDialog::finished, this, [this] {
        if (!m_busy) {
            deleteLater();
        }
    });
    // Outro arquivo pode chegar enquanto a prévia está sendo calculada.
    connect(&editor, &PictureEditor::historyChanged, this, &QDialog::reject);
    connect(&editor, &PictureEditor::selectionChanged, this, &QDialog::reject);
}

AdjustmentDialog::~AdjustmentDialog()
{
    // workers é emprestado pela janela, que também pode estar saindo.
    m_rendering->cancel();
    m_rendering->waitForFinished();
}

QSlider *AdjustmentDialog::slider(
    QVBoxLayout &column, const QString &name, const QString &label, int limit)
{
    auto *control = new QSlider(Qt::Horizontal, this);
    control->setObjectName(name);
    control->setRange(-limit, limit);
    control->setAccessibleName(label);
    auto *caption = new QLabel(label, this);
    caption->setBuddy(control);
    auto *value = new QLabel(u"0"_s, this);
    auto *row = new QHBoxLayout;
    row->addWidget(caption);
    row->addStretch();
    row->addWidget(value);
    column.addLayout(row);
    column.addWidget(control);
    connect(control, &QSlider::valueChanged, value,
        [value](int amount) { value->setText(QString::number(amount)); });
    connect(control, &QSlider::valueChanged, this, &AdjustmentDialog::requestPreview);
    return control;
}

void AdjustmentDialog::start()
{
    if (m_first != nullptr) {
        showAtSide();
        return;
    }
    m_applying = true;
    render(m_kind == Kind::Invert ? domain::invertMatrix : domain::saturationMatrix(-1));
    QTimer::singleShot(250, this, &AdjustmentDialog::showAtSide);
}

void AdjustmentDialog::showAtSide()
{
    if (m_closed) {
        return;
    }
    adjustSize();
    const QRect screenArea = m_canvas.screen()->availableGeometry();
    const QPoint corner = m_canvas.mapToGlobal(m_canvas.rect().bottomRight());
    const int left = std::min(corner.x() + 8, screenArea.right() - width() - 8);
    const int top = std::min(corner.y(), screenArea.bottom()) - height() - 50;
    move(std::max(screenArea.left(), left), std::max(screenArea.top(), top));
    show();
}

void AdjustmentDialog::requestPreview()
{
    const double first = m_first->value();
    const double second = m_second->value() / 100.0;
    const domain::Adjustment values = m_kind == Kind::HueSaturation
        ? domain::Adjustment {.saturation = second, .hue = first}
        : domain::Adjustment {.brightness = first / 100, .contrast = second};
    const domain::ColorMatrix matrix = domain::adjustmentMatrix(values);
    if (m_busy) {
        // Enquanto o controle anda, ainda mostramos quadros completos de figuras grandes.
        m_pending = matrix;
        return;
    }
    render(matrix);
}

void AdjustmentDialog::render(const domain::ColorMatrix &matrix)
{
    m_busy = true;
    m_progress->show();
    m_rendering->setFuture(QtConcurrent::run(
        [adjustment = m_adjustment, matrix, &workers = m_workers](QPromise<Rendered> &promise) {
            promise.addResult(
                adjustment.render(matrix, workers, [&promise] { return promise.isCanceled(); }));
        }));
}

void AdjustmentDialog::ready()
{
    m_busy = false;
    if (m_closed) {
        deleteLater();
        return;
    }
    Rendered result = m_rendering->future().takeResult();
    if (!result.has_value()) {
        reject();
        QMessageBox::warning(
            parentWidget(), windowTitle(), tr("Not enough memory for this adjustment."));
        return;
    }
    m_preview = std::move(*result);
    m_canvas.updatePicture(m_editor.picture().replacing(*m_preview));
    if (m_pending.has_value()) {
        const domain::ColorMatrix matrix = *m_pending;
        m_pending.reset();
        render(matrix);
        return;
    }
    m_progress->hide();
    if (m_applying) {
        accept();
    }
}

void AdjustmentDialog::done(int result)
{
    if (m_closed) {
        return;
    }
    if (result == QDialog::Accepted && m_busy) {
        if (!m_applying) {
            m_applying = true;
            m_first->setEnabled(false);
            m_second->setEnabled(false);
            m_apply->setEnabled(false);
        }
        return;
    }
    m_closed = true;
    m_rendering->cancel();
    if (result == QDialog::Accepted && m_preview.has_value()) {
        m_editor.apply([this](application::PictureHistory &history) {
            return application::applyAdjustment(history, *m_preview);
        });
    } else if (m_preview.has_value()) {
        m_canvas.updatePicture(m_editor.picture());
    }
    QDialog::done(result);
}

} // namespace click::ui
