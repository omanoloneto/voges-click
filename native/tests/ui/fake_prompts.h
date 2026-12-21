#pragma once

#include "ui/prompts.h"

#include <QStringList>

// Responde o que o teste combinou e guarda o que foi perguntado.
class FakePrompts final : public click::ui::Prompts {
public:
    click::ui::UnsavedChoice unsavedAnswer = click::ui::UnsavedChoice::Cancel;
    std::optional<click::ui::ChosenFile> fileAnswer;
    QStringList filesToOpen;
    QStringList askedToSave;
    QStringList suggestedNames;
    std::optional<click::application::SaveFormat> suggestedFormat;
    QStringList warnings;
    std::optional<QString> layerNameAnswer;
    std::optional<QSize> sizeAnswer;
    std::optional<click::domain::Rgba> colorAnswer;
    std::optional<click::ui::TextRequest> textAnswer;
    std::optional<click::ui::ResizeRequest> resizeAnswer;
    std::optional<QSize> askedSize;

    [[nodiscard]] click::ui::UnsavedChoice askToSave(
        QWidget * /*parent*/, const QString &name) override
    {
        askedToSave << name;
        return unsavedAnswer;
    }

    [[nodiscard]] QStringList chooseOpenFiles(
        QWidget * /*parent*/, const QString & /*title*/, const QString & /*filter*/) override
    {
        return filesToOpen;
    }

    [[nodiscard]] std::optional<click::ui::ChosenFile> chooseSaveFile(QWidget * /*parent*/,
        const QString &suggestedName, click::application::SaveFormat format) override
    {
        suggestedNames << suggestedName;
        suggestedFormat = format;
        return fileAnswer;
    }

    void warn(QWidget * /*parent*/, const QString & /*title*/, const QString &message) override
    {
        warnings << message;
    }

    [[nodiscard]] std::optional<click::domain::Rgba> askColor(
        QWidget * /*parent*/, click::domain::Rgba /*initial*/) override
    {
        return colorAnswer;
    }

    [[nodiscard]] std::optional<QSize> askPictureSize(QWidget * /*parent*/, QSize initial) override
    {
        askedSize = initial;
        return sizeAnswer;
    }

    [[nodiscard]] std::optional<click::ui::ResizeRequest> askResize(
        QWidget * /*parent*/, QSize /*current*/) override
    {
        return resizeAnswer;
    }

    [[nodiscard]] std::optional<click::ui::TextRequest> askText(QWidget * /*parent*/) override
    {
        return textAnswer;
    }

    [[nodiscard]] std::optional<QString> askLayerName(
        QWidget * /*parent*/, const QString & /*current*/) override
    {
        return layerNameAnswer;
    }
};
