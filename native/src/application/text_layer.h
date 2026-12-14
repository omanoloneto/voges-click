#pragma once

#include "application/picture_history.h"
#include "domain/color.h"
#include "domain/geometry.h"
#include "domain/rgba_image.h"

#include <optional>
#include <string>
#include <string_view>

namespace click::application {

struct TextStyle {
    // em pixels da figura
    double size = 48;
    bool bold = false;
    domain::Rgba color;
};

// Desenha texto: formar e rasterizar letras fica com quem sabe de fontes.
class TextRenderer {
public:
    virtual ~TextRenderer() = default;

    // O texto, uma linha por "\n", num pedaço do tamanho dele e transparente em volta; vazio
    // quando não sai nenhum pixel.
    [[nodiscard]] virtual std::optional<domain::RgbaImage> render(
        std::string_view text, const TextStyle &style) const = 0;
};

// O nome da camada de um texto: a primeira linha, com até 30 letras.
[[nodiscard]] std::string textLayerName(std::string_view text);

// O texto numa camada nova logo acima da ativa, com o canto de cima à esquerda em at, como no
// 1.x. Espaços nas pontas não contam; um texto vazio não faz nada.
bool addTextLayer(PictureHistory &history, const TextRenderer &renderer, std::string_view text,
    domain::Point at, const TextStyle &style);

} // namespace click::application
