#pragma once

#include "application/picture_history.h"
#include "domain/blend_mode.h"

#include <cstddef>
#include <string_view>

// O que o menu Camada e o painel de camadas fazem, como passos do desfazer. Cada um devolve se
// a figura ou a camada ativa mudou; o que não muda nada não vira passo.
namespace click::application {

// Uma camada vazia logo acima da ativa, que passa a ser a ativa.
bool addLayer(PictureHistory &history, std::string_view name);
bool duplicateLayer(PictureHistory &history);
// A última camada nunca sai. A de baixo vira a ativa.
bool deleteLayer(PictureHistory &history);
bool mergeDown(PictureHistory &history);
bool flatten(PictureHistory &history);
// De um lugar da pilha para outro, contados de baixo.
bool moveLayer(PictureHistory &history, std::size_t from, std::size_t to);
// step lugares para cima (ou para baixo, se negativo); para no topo e no fundo.
bool moveActiveLayer(PictureHistory &history, int step);
bool moveActiveLayerToTop(PictureHistory &history);
bool moveActiveLayerToBottom(PictureHistory &history);
// A camada step lugares acima da ativa vira a ativa. Não é passo do desfazer.
bool activateLayerBy(PictureHistory &history, int step);
// Sem espaços nas pontas; um nome vazio é ignorado.
bool renameLayer(PictureHistory &history, int id, std::string_view name);
bool setLayerVisible(PictureHistory &history, int id, bool visible);
bool toggleActiveLayerVisible(PictureHistory &history);
// Os tiques seguidos de um controle deslizante na mesma camada contam como um passo só.
bool setActiveLayerOpacity(PictureHistory &history, double opacity);
bool setActiveLayerBlend(PictureHistory &history, domain::BlendMode blend);
// A camada ativa dx pixels para a direita e dy para baixo, com tudo o que ela tem.
bool moveActiveLayerBy(PictureHistory &history, int dx, int dy);
// A camada ativa como fica depois de andar dx e dy, para mostrar durante a arrastada.
[[nodiscard]] domain::Document withActiveLayerMoved(const PictureHistory &history, int dx, int dy);

} // namespace click::application
