#pragma once

#include "application/image_clipboard.h"

#include <optional>

// Guarda a última imagem escrita, como a área de transferência guardaria.
class FakeImageClipboard final : public click::application::ImageClipboard {
public:
    std::optional<click::application::ClipboardImage> held;

    void write(const click::domain::RgbaImage &pixels, std::uint64_t mark) override
    {
        held = click::application::ClipboardImage {.pixels = pixels, .mark = mark};
    }

    [[nodiscard]] std::expected<click::application::ClipboardImage,
        click::application::PasteFailure>
    read() const override
    {
        if (!held.has_value()) {
            return std::unexpected(click::application::PasteFailure::Empty);
        }
        return *held;
    }
};
