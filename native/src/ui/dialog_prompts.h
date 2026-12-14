#pragma once

#include "ui/prompts.h"

namespace click::ui {

class DialogPrompts final : public Prompts {
public:
    [[nodiscard]] UnsavedChoice askToSave(QWidget *parent, const QString &name) override;
    [[nodiscard]] std::optional<ChosenFile> chooseSaveFile(
        QWidget *parent, const QString &suggestedName, application::SaveFormat format) override;
    void warn(QWidget *parent, const QString &title, const QString &message) override;
    [[nodiscard]] std::optional<domain::Rgba> askColor(
        QWidget *parent, domain::Rgba initial) override;
    [[nodiscard]] std::optional<QSize> askPictureSize(QWidget *parent, QSize initial) override;
    [[nodiscard]] std::optional<QString> askLayerName(
        QWidget *parent, const QString &current) override;
};

} // namespace click::ui
