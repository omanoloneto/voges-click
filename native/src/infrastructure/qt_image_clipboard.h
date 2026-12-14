#pragma once

#include "application/image_clipboard.h"

namespace click::infrastructure {

// A área de transferência pelo QClipboard: a imagem vai como imagem, para qualquer app colar, e a
// marca num tipo só deste app.
class QtImageClipboard final : public application::ImageClipboard {
public:
    void write(const domain::RgbaImage &pixels, std::uint64_t mark) override;
    [[nodiscard]] std::expected<application::ClipboardImage, application::PasteFailure>
    read() const override;
};

} // namespace click::infrastructure
