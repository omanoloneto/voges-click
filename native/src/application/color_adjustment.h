#pragma once

#include "application/picture_history.h"
#include "application/workers.h"
#include "domain/color_matrix.h"
#include "domain/selection.h"

#include <cstdint>
#include <expected>
#include <functional>
#include <memory>

namespace click::application {

enum class AdjustmentFailure : std::uint8_t { Cancelled, OutOfMemory };

// As prévias partem dos mesmos pixels, mesmo que o editor já mostre outra figura.
class ColorAdjustment {
public:
    ColorAdjustment(const PictureHistory &history, std::shared_ptr<const domain::Selection> inside);

    // A camada pronta para mostrar ou aplicar. cancelled pode ser chamada por várias tarefas.
    [[nodiscard]] std::expected<domain::Layer, AdjustmentFailure> render(
        const domain::ColorMatrix &matrix, Workers &workers,
        const std::function<bool()> &cancelled = {}) const;

private:
    domain::Layer m_before;
    std::shared_ptr<const domain::Selection> m_inside;
    domain::PixelRect m_area;
};

// Aplica a prévia sobre a figura de que ela partiu. Sem mudança, não há passo de desfazer.
[[nodiscard]] bool applyAdjustment(PictureHistory &history, const domain::Layer &adjusted);

} // namespace click::application
