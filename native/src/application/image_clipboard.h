#pragma once

#include "domain/rgba_image.h"

#include <cstdint>
#include <expected>
#include <optional>

namespace click::application {

// Uma imagem na área de transferência. mark diz qual cópia deste app ela é: uma imagem de outro
// lugar não tem.
struct ClipboardImage {
    domain::RgbaImage pixels;
    std::optional<std::uint64_t> mark;
};

enum class PasteFailure : std::uint8_t {
    // não há imagem na área de transferência
    Empty,
    // passa do tamanho de figura que o app abre
    TooLarge,
};

// A área de transferência do sistema, para imagens.
class ImageClipboard {
public:
    virtual ~ImageClipboard() = default;

    virtual void write(const domain::RgbaImage &pixels, std::uint64_t mark) = 0;
    [[nodiscard]] virtual std::expected<ClipboardImage, PasteFailure> read() const = 0;
};

} // namespace click::application
