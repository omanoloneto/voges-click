#pragma once

#include "application/picture_history.h"
#include "application/workers.h"
#include "domain/free_transform.h"
#include "domain/layer.h"
#include "domain/rgba_image.h"
#include "domain/selection.h"

#include <cstdint>
#include <optional>

namespace click::application {

// O que a transformação livre levantou da camada ativa: a parte selecionada, ou tudo o que ela
// tem, numa caixa que se move, estica e gira antes de voltar, como no 1.x.
class FloatingPiece {
public:
    // Vazia numa camada escondida ou quando não há nada para levantar.
    [[nodiscard]] static std::optional<FloatingPiece> lift(
        const PictureHistory &history, const domain::Selection *inside);

    [[nodiscard]] domain::FreeTransform &transform() noexcept { return m_transform; }
    [[nodiscard]] const domain::FreeTransform &transform() const noexcept { return m_transform; }

    // Se a figura ainda é aquela de onde a peça saiu: outra camada ativa ou outro passo a desfaz.
    [[nodiscard]] bool fits(const PictureHistory &history) const noexcept;

    // A figura com a peça onde está agora. smooth mistura os pixels vizinhos; sem ele é mais
    // rápido, para mostrar enquanto se arrasta.
    [[nodiscard]] domain::Document placed(
        const PictureHistory &history, Workers &workers, bool smooth) const;

    // Guarda a peça onde está como um passo do desfazer; nada quando ela não saiu do lugar.
    bool apply(PictureHistory &history, Workers &workers) const;

private:
    FloatingPiece(domain::RgbaImage piece, domain::Layer rest, domain::FreeTransform transform,
        int layerId, std::uint64_t revision);

    domain::RgbaImage m_piece;
    // a camada sem a peça
    domain::Layer m_rest;
    domain::FreeTransform m_transform;
    int m_layerId;
    std::uint64_t m_revision;
};

} // namespace click::application
