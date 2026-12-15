#pragma once

#include "application/text_layer.h"

namespace click::infrastructure {

// O texto pelo QPainter, na fonte de interface do sistema.
class QtTextRenderer final : public application::TextRenderer {
public:
    [[nodiscard]] std::optional<domain::RgbaImage> render(
        std::string_view text, const application::TextStyle &style) const override;
};

} // namespace click::infrastructure
