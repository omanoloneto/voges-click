#pragma once

#include "application/picture_file.h"
#include "application/save_format.h"
#include "domain/document.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace click::application {

// De onde a figura veio e para onde o Salvar grava.
struct PictureSource {
    // vazio numa figura nova
    std::string name;
    // onde o Salvar grava sem perguntar; vazio pede um lugar
    std::optional<std::filesystem::path> path;
    SaveFormat format = SaveFormat::Psd;

    bool operator==(const PictureSource &) const = default;
};

// Um arquivo aberto. O que não veio inteiro, ou que o app não salva no mesmo formato, nunca é
// gravado por cima: o Salvar pede um arquivo novo.
[[nodiscard]] PictureSource openedFrom(const std::filesystem::path &path, ReadLoss loss);

// Para onde o Salvar grava sem perguntar; vazio quando precisa pedir um lugar, como num arquivo
// sem camadas que ganhou camadas.
[[nodiscard]] std::optional<std::filesystem::path> savePathOf(
    const PictureSource &source, const domain::Document &picture);

// O formato que o Salvar como propõe.
[[nodiscard]] SaveFormat saveAsFormatOf(
    const PictureSource &source, const domain::Document &picture) noexcept;

// O nome que o Salvar como propõe: o do arquivo com a extensão do formato.
[[nodiscard]] std::string suggestedFileName(
    const PictureSource &source, SaveFormat format, std::string_view untitled);

struct SaveLocation {
    std::filesystem::path path;
    SaveFormat format = SaveFormat::Psd;

    bool operator==(const SaveLocation &) const = default;
};

// O lugar escolhido no diálogo: a extensão digitada manda no formato; sem ela, vale o tipo
// escolhido, e a extensão dele é acrescentada.
[[nodiscard]] SaveLocation locate(const std::filesystem::path &chosen, SaveFormat chosenFormat);

// Se o arquivo gravado guarda tudo da figura. Quando não guarda, foi uma cópia achatada e a
// figura continua por salvar.
[[nodiscard]] bool keepsEverything(SaveFormat format, const domain::Document &picture) noexcept;

} // namespace click::application
