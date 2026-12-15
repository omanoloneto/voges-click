#pragma once

#include "application/picture_file.h"

#include <optional>

// Não grava nada: guarda o que pediram e devolve a resposta combinada.
class FakePictureWriter final : public click::application::PictureWriter {
public:
    std::expected<void, click::application::WriteFailure> answer;
    mutable std::optional<std::filesystem::path> writtenPath;
    mutable std::optional<click::application::SaveFormat> writtenFormat;
    mutable int writes = 0;

    [[nodiscard]] std::expected<std::vector<std::uint8_t>, click::application::WriteFailure> write(
        const click::domain::Document & /*document*/,
        click::application::SaveFormat /*format*/) const override
    {
        return std::vector<std::uint8_t> {};
    }

    [[nodiscard]] std::expected<void, click::application::WriteFailure> writeFile(
        const click::domain::Document & /*document*/, click::application::SaveFormat format,
        const std::filesystem::path &path) const override
    {
        ++writes;
        writtenPath = path;
        writtenFormat = format;
        return answer;
    }
};
