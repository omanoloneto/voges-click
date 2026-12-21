#pragma once

#include "application/picture_file.h"

#include <map>
#include <optional>

// Devolve a resposta combinada para o arquivo ou a padrão.
class FakePictureReader final : public click::application::PictureReader {
public:
    using Answer = std::expected<click::application::ReadPicture, click::application::ReadFailure>;
    Answer answer = std::unexpected(click::application::ReadFailure::CouldNotRead);
    std::map<std::filesystem::path, Answer> answers;
    mutable std::optional<std::filesystem::path> asked;

    [[nodiscard]] std::expected<click::application::ReadPicture, click::application::ReadFailure>
    readFile(const std::filesystem::path &path) const override
    {
        asked = path;
        if (const auto it = answers.find(path); it != answers.end()) {
            return it->second;
        }
        return answer;
    }
};
