#include "ui/dialog_prompts.h"

#include <QCoreApplication>
#include <QFileDialog>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QStringList>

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

} // namespace click::ui
