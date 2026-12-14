#pragma once

#include "application/text_layer.h"

#include <string>

// Um retângulo da cor do texto, 10 px de largura por letra e do tamanho pedido de altura.
class FakeTextRenderer final : public click::application::TextRenderer {
public:
    mutable std::string asked;
    mutable click::application::TextStyle askedStyle;

    [[nodiscard]] std::optional<click::domain::RgbaImage> render(
        std::string_view text, const click::application::TextStyle &style) const override
    {
        asked = std::string(text);
        askedStyle = style;
        click::domain::RgbaImage image(
            static_cast<int>(text.size()) * 10, static_cast<int>(style.size));
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                image.setPixel(x, y, style.color);
            }
        }
        return image;
    }
};
