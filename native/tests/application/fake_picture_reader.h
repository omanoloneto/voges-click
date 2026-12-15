#pragma once

#include "application/picture_file.h"

#include <optional>

// Devolve sempre a mesma resposta e guarda o caminho pedido.
class FakePictureReader final : public click::application::PictureReader {
public:
    std::expected<click::application::ReadPicture, click::application::ReadFailure> answer =
        std::unexpected(click::application::ReadFailure::CouldNotRead);
    mutable std::optional<std::filesystem::path> asked;

    [[nodiscard]] std::expected<click::application::ReadPicture, click::application::ReadFailure>
    readFile(const std::filesystem::path &path) const override
    {
        asked = path;
        return answer;
    }
};
