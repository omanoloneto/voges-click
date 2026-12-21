#pragma once

#include "ui/prompts.h"

namespace click::ui {

class DialogPrompts final : public Prompts {
public:
    [[nodiscard]] UnsavedChoice askToSave(QWidget *parent, const QString &name) override;
    [[nodiscard]] QStringList chooseOpenFiles(
        QWidget *parent, const QString &title, const QString &filter) override;
    [[nodiscard]] std::optional<ChosenFile> chooseSaveFile(
        QWidget *parent, const QString &suggestedName, application::SaveFormat format) override;
    void warn(QWidget *parent, const QString &title, const QString &message) override;
    [[nodiscard]] std::optional<domain::Rgba> askColor(
        QWidget *parent, domain::Rgba initial) override;
    [[nodiscard]] std::optional<QSize> askPictureSize(QWidget *parent, QSize initial) override;
    [[nodiscard]] std::optional<ResizeRequest> askResize(QWidget *parent, QSize current) override;
    [[nodiscard]] std::optional<TextRequest> askText(QWidget *parent) override;
    [[nodiscard]] std::optional<QString> askLayerName(
        QWidget *parent, const QString &current) override;

private:
    // o tamanho e o negrito do último texto ficam para o próximo da sessão, como no 1.x
    int m_textSize = 48;
    bool m_textBold = false;
};

} // namespace click::ui
