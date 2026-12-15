#pragma once

#include "application/picture_history.h"
#include "application/workers.h"
#include "domain/color.h"
#include "domain/geometry.h"
#include "domain/rgba_image.h"
#include "domain/selection.h"

#include <optional>
#include <string_view>

namespace click::application {

// A seleção, ou a camada inteira sem ela, coberta por color, como o Alt+Delete do 1.x. Só numa
// camada visível; devolve se pintou.
bool fillSelected(
    PictureHistory &history, Workers &workers, domain::Rgba color, const domain::Selection *inside);

// O que está dentro da seleção sai da camada ativa, como o Delete do 1.x.
bool clearSelected(PictureHistory &history, Workers &workers, const domain::Selection &inside);

// Um pedaço de figura e onde o canto de cima à esquerda dele fica nela.
struct Piece {
    domain::RgbaImage pixels;
    int left = 0;
    int top = 0;
};

// A parte selecionada da camada ativa, transparente fora da seleção, ou tudo o que a figura mostra
// dela sem seleção. É o que o Ctrl+C copia.
[[nodiscard]] Piece selectedPiece(const PictureHistory &history, const domain::Selection *inside);

// Ctrl+J: uma camada nova com a parte selecionada, no mesmo lugar, ou uma cópia da camada inteira
// sem seleção.
bool layerFromSelection(
    PictureHistory &history, const domain::Selection *inside, std::string_view name);

// Uma imagem colada, numa camada nova acima da ativa.
bool pasteAsLayer(PictureHistory &history, const Piece &piece, std::string_view name);

// A figura cortada em area, sem perder o que as camadas têm fora dela. Nada muda quando area não
// corta nada.
bool cropTo(PictureHistory &history, const domain::PixelRect &area);

} // namespace click::application
