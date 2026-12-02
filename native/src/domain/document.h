#pragma once

#include "domain/layer.h"

#include <vector>

namespace click::domain {

// O tamanho da figura e as camadas dela, a de baixo primeiro. Nunca muda no
// lugar: toda edição faz outro, e o antigo vira um passo do desfazer.
class Document {
public:
    // Precisa de ao menos uma camada, e de ids diferentes entre elas.
    Document(int width, int height, std::vector<Layer> layers);

    [[nodiscard]] int width() const noexcept { return m_width; }
    [[nodiscard]] int height() const noexcept { return m_height; }
    [[nodiscard]] const std::vector<Layer> &layers() const noexcept { return m_layers; }

    // Mais que uma folha simples de pixels: um arquivo sem camadas perderia algo.
    [[nodiscard]] bool isLayered() const noexcept;

    [[nodiscard]] Document withLayers(std::vector<Layer> layers) const;
    // A camada de mesmo id trocada por layer.
    [[nodiscard]] Document replacing(const Layer &layer) const;

private:
    int m_width;
    int m_height;
    std::vector<Layer> m_layers;
};

} // namespace click::domain
