#pragma once

#include "application/picture_file.h"

namespace click::infrastructure {

// PSD pelo leitor próprio; os outros formatos pelos leitores de imagem do Qt,
// com o mesmo limite de memória. Um PSD que o leitor próprio não abre camada a
// camada abre achatado se algum leitor do Qt souber lê-lo.
class ImageFileReader final : public application::PictureReader {
public:
    [[nodiscard]] std::expected<application::ReadPicture, application::ReadFailure> readFile(
        const std::filesystem::path &path) const override;

    // Os bytes de um arquivo já lido.
    [[nodiscard]] static std::expected<application::ReadPicture, application::ReadFailure> read(
        std::span<const std::uint8_t> bytes);
};

// PSD pelo escritor próprio; PNG, JPEG e BMP pelos escritores de imagem do Qt.
class ImageFileWriter final : public application::PictureWriter {
public:
    [[nodiscard]] std::expected<std::vector<std::uint8_t>, application::WriteFailure> write(
        const domain::Document &document, application::SaveFormat format) const override;

    [[nodiscard]] std::expected<void, application::WriteFailure> writeFile(
        const domain::Document &document, application::SaveFormat format,
        const std::filesystem::path &path) const override;
};

} // namespace click::infrastructure
