#include "ui/dialog_prompts.h"

#include "domain/picture_limits.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStringList>

#include <algorithm>
#include <cmath>
#include <cstdint>

using namespace Qt::StringLiterals;

namespace click::ui {

namespace {

QString filterOf(application::SaveFormat format)
{
    switch (format) {
    case application::SaveFormat::Psd:
        return u"Photoshop (*.psd)"_s;
    case application::SaveFormat::Png:
        return u"PNG (*.png)"_s;
    case application::SaveFormat::Jpeg:
        return u"JPEG (*.jpg *.jpeg)"_s;
    case application::SaveFormat::Bmp:
        return u"BMP (*.bmp)"_s;
    }
    return {};
}

// Enter confirma, como em todo diálogo; Shift+Enter fica com o campo, que começa outra linha.
class EnterConfirms final : public QObject {
public:
    explicit EnterConfirms(QDialog &dialog)
        : QObject(&dialog)
        , m_dialog(dialog)
    {
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (const auto *key = dynamic_cast<QKeyEvent *>(event);
            key != nullptr && event->type() == QEvent::KeyPress) {
            const bool enter = key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter;
            if (enter && !key->modifiers().testFlag(Qt::ShiftModifier)) {
                m_dialog.accept();
                return true;
            }
        }
        return QObject::eventFilter(watched, event);
    }

private:
    QDialog &m_dialog;
};

} // namespace

UnsavedChoice DialogPrompts::askToSave(QWidget *parent, const QString &name)
{
    QMessageBox box(parent);
    box.setIcon(QMessageBox::Warning);
    box.setText(QCoreApplication::translate("Prompts", "Do you want to save the changes to “%1”?")
            .arg(name));
    box.setInformativeText(QCoreApplication::translate(
        "Prompts", "Your changes will be lost if you don’t save them."));
    box.setStandardButtons(QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    box.setDefaultButton(QMessageBox::Save);
    switch (box.exec()) {
    case QMessageBox::Save:
        return UnsavedChoice::Save;
    case QMessageBox::Discard:
        return UnsavedChoice::Discard;
    default:
        return UnsavedChoice::Cancel;
    }
}

QStringList DialogPrompts::chooseOpenFiles(
    QWidget *parent, const QString &title, const QString &filter)
{
    return QFileDialog::getOpenFileNames(parent, title, {}, filter);
}

std::optional<ChosenFile> DialogPrompts::chooseSaveFile(
    QWidget *parent, const QString &suggestedName, application::SaveFormat format)
{
    QStringList filters;
    for (const application::SaveFormat each : application::saveFormats) {
        filters << filterOf(each);
    }
    QString selected = filterOf(format);
    const QString path =
        QFileDialog::getSaveFileName(parent, QCoreApplication::translate("Prompts", "Save picture"),
            suggestedName, filters.join(u";;"_s), &selected);
    if (path.isEmpty()) {
        return std::nullopt;
    }
    application::SaveFormat chosen = format;
    for (const application::SaveFormat each : application::saveFormats) {
        if (filterOf(each) == selected) {
            chosen = each;
        }
    }
    return ChosenFile {.path = path, .format = chosen};
}

void DialogPrompts::warn(QWidget *parent, const QString &title, const QString &message)
{
    QMessageBox::warning(parent, title, message);
}

std::optional<ResizeRequest> DialogPrompts::askResize(QWidget *parent, QSize current)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(QCoreApplication::translate("Prompts", "Resize picture"));
    const auto side = [&dialog](int value) {
        auto *box = new QSpinBox(&dialog);
        box->setRange(1, domain::maxPictureSide);
        box->setValue(value);
        box->setSuffix(u" px"_s);
        return box;
    };
    QSpinBox *width = side(current.width());
    QSpinBox *height = side(current.height());
    auto *proportions =
        new QCheckBox(QCoreApplication::translate("Prompts", "Keep proportions"), &dialog);
    proportions->setChecked(true);
    auto *stretch =
        new QCheckBox(QCoreApplication::translate("Prompts", "Stretch the drawing"), &dialog);
    stretch->setChecked(true);
    stretch->setToolTip(QCoreApplication::translate(
        "Prompts", "Off: only the canvas grows or shrinks, and the drawing stays the same size."));
    // um lado puxa o outro quando as proporções ficam
    bool following = false;
    const auto follow = [&](QSpinBox *changed, QSpinBox *other, double ratio) {
        if (following || !proportions->isChecked()) {
            return;
        }
        following = true;
        other->setValue(std::max(1, static_cast<int>(std::lround(changed->value() * ratio))));
        following = false;
    };
    const double tall = static_cast<double>(current.height()) / current.width();
    QObject::connect(
        width, &QSpinBox::valueChanged, &dialog, [&, tall] { follow(width, height, tall); });
    QObject::connect(
        height, &QSpinBox::valueChanged, &dialog, [&, tall] { follow(height, width, 1 / tall); });
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    auto *form = new QFormLayout(&dialog);
    form->addRow(QCoreApplication::translate("Prompts", "Width:"), width);
    form->addRow(QCoreApplication::translate("Prompts", "Height:"), height);
    form->addRow(proportions);
    form->addRow(stretch);
    form->addRow(buttons);
    if (dialog.exec() != QDialog::Accepted) {
        return std::nullopt;
    }
    return ResizeRequest {
        .size = QSize(width->value(), height->value()), .stretch = stretch->isChecked()};
}

std::optional<TextRequest> DialogPrompts::askText(QWidget *parent)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(QCoreApplication::translate("Prompts", "Text"));
    auto *text = new QPlainTextEdit(&dialog);
    text->setPlaceholderText(QCoreApplication::translate("Prompts", "What to write"));
    text->installEventFilter(new EnterConfirms(dialog));
    auto *size = new QSpinBox(&dialog);
    size->setRange(4, 1000);
    size->setValue(m_textSize);
    size->setSuffix(u" px"_s);
    auto *bold = new QCheckBox(QCoreApplication::translate("Prompts", "Bold"), &dialog);
    bold->setChecked(m_textBold);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    auto *form = new QFormLayout(&dialog);
    form->addRow(text);
    form->addRow(QCoreApplication::translate("Prompts", "Size:"), size);
    form->addRow(bold);
    form->addRow(buttons);
    if (dialog.exec() != QDialog::Accepted || text->toPlainText().trimmed().isEmpty()) {
        return std::nullopt;
    }
    m_textSize = size->value();
    m_textBold = bold->isChecked();
    return TextRequest {.text = text->toPlainText(), .size = m_textSize, .bold = m_textBold};
}

std::optional<QString> DialogPrompts::askLayerName(QWidget *parent, const QString &current)
{
    bool accepted = false;
    QString name =
        QInputDialog::getText(parent, QCoreApplication::translate("Prompts", "Rename layer"),
            QCoreApplication::translate("Prompts", "Name:"), QLineEdit::Normal, current, &accepted);
    if (!accepted) {
        return std::nullopt;
    }
    return name;
}

std::optional<domain::Rgba> DialogPrompts::askColor(QWidget *parent, domain::Rgba initial)
{
    const QColor color = QColorDialog::getColor(QColor(initial.r, initial.g, initial.b), parent);
    if (!color.isValid()) {
        return std::nullopt;
    }
    return domain::Rgba {.r = static_cast<std::uint8_t>(color.red()),
        .g = static_cast<std::uint8_t>(color.green()),
        .b = static_cast<std::uint8_t>(color.blue()),
        .a = 255};
}

std::optional<QSize> DialogPrompts::askPictureSize(QWidget *parent, QSize initial)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(QCoreApplication::translate("Prompts", "New picture"));
    const auto side = [&dialog](int value) {
        auto *box = new QSpinBox(&dialog);
        box->setRange(1, domain::maxPictureSide);
        box->setValue(value);
        box->setSuffix(u" px"_s);
        return box;
    };
    QSpinBox *width = side(initial.width());
    QSpinBox *height = side(initial.height());
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    auto *form = new QFormLayout(&dialog);
    form->addRow(QCoreApplication::translate("Prompts", "Width:"), width);
    form->addRow(QCoreApplication::translate("Prompts", "Height:"), height);
    form->addRow(buttons);
    if (dialog.exec() != QDialog::Accepted) {
        return std::nullopt;
    }
    return QSize(width->value(), height->value());
}

} // namespace click::ui
