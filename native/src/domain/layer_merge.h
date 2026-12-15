#pragma once

#include "domain/document.h"
#include "domain/layer.h"

namespace click::domain {

// upper junto com lower, a camada logo abaixo dela, na camada lower: parece igual a antes quando
// lower mistura no modo normal. Uma lower escondida some; o resultado aparece, com opacidade 1.
// Se as duas juntas passarem do tamanho máximo, fica só o que cabe na figura.
[[nodiscard]] Layer mergedDown(const Document &picture, const Layer &lower, const Layer &upper);

// Uma camada só com o que a figura mostra, no lugar e com o nome da de baixo.
[[nodiscard]] Document flattenedDocument(const Document &picture);

} // namespace click::domain
