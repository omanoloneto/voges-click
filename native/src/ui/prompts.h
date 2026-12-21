#pragma once

#include "application/save_format.h"
#include "domain/color.h"

#include <QSize>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <optional>

class QWidget;

namespace click::ui {

enum class UnsavedChoice : std::uint8_t {
    Save,
    Discard,
    Cancel,
};

struct ChosenFile {
    QString path;
    // o tipo escolhido na lista do diálogo
    application::SaveFormat format;
};

struct TextRequest {
    QString text;
    // em pixels da figura
    int size = 48;
    bool bold = false;
};

struct ResizeRequest {
    QSize size;
    // falso: só a folha muda de tamanho, e o desenho fica como está
    bool stretch = true;
};

// O que a janela pergunta ou avisa a quem usa, em diálogos do sistema.
class Prompts {
public:
    virtual ~Prompts() = default;

    [[nodiscard]] virtual UnsavedChoice askToSave(QWidget *parent, const QString &name) = 0;
    [[nodiscard]] virtual QStringList chooseOpenFiles(
        QWidget *parent, const QString &title, const QString &filter) = 0;
    // Vazio quando a pessoa desistiu.
    [[nodiscard]] virtual std::optional<ChosenFile> chooseSaveFile(
        QWidget *parent, const QString &suggestedName, application::SaveFormat format) = 0;
    virtual void warn(QWidget *parent, const QString &title, const QString &message) = 0;
    // Uma cor do seletor do sistema, começando em initial; vazia quando a pessoa desistiu.
    [[nodiscard]] virtual std::optional<domain::Rgba> askColor(
        QWidget *parent, domain::Rgba initial) = 0;
    // O tamanho de uma figura nova, começando em initial; vazio quando a pessoa desistiu.
    [[nodiscard]] virtual std::optional<QSize> askPictureSize(QWidget *parent, QSize initial) = 0;
    // O tamanho novo da figura, começando em current; vazio quando a pessoa desistiu.
    [[nodiscard]] virtual std::optional<ResizeRequest> askResize(
        QWidget *parent, QSize current) = 0;
    // O texto a escrever na figura; vazio quando a pessoa desistiu.
    [[nodiscard]] virtual std::optional<TextRequest> askText(QWidget *parent) = 0;
    // O nome novo de uma camada; vazio quando a pessoa desistiu.
    [[nodiscard]] virtual std::optional<QString> askLayerName(
        QWidget *parent, const QString &current) = 0;
};

} // namespace click::ui
