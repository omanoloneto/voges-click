#pragma once

#include "application/picture_history.h"
#include "application/workers.h"
#include "domain/document.h"
#include "domain/pen_stroke.h"
#include "domain/pixel_rect.h"
#include "domain/selection.h"

#include <optional>

namespace click::application {

// Uma arrastada do lápis, do pincel ou da borracha na camada ativa. Enquanto
// dura, preview() é a figura com o traço até ali; finish() a guarda como um
// passo do desfazer. Como no 1.x: só pinta camada visível, a tinta fica dentro
// da figura, e a camada cresce até cobrir a figura toda.
class PaintStroke {
public:
    // history e workers precisam viver mais que o traço. start em pixels da figura;
    // pressure de 0 a 1, e o mouse dá 1. A área de cada movimento é pintada
    // tile a tile, pelas workers.
    // Com inside, a tinta só fica dentro da seleção, que precisa viver mais que o traço.
    PaintStroke(PictureHistory &history, Workers &workers, const domain::Pen &pen,
        domain::Point start, double pressure = 1, const domain::Selection *inside = nullptr);

    // Falso quando a camada ativa está escondida: nada é pintado.
    [[nodiscard]] bool paints() const noexcept { return m_stroke.has_value(); }

    // A parte da figura que o começo do traço já mudou.
    [[nodiscard]] std::optional<domain::PixelRect> started() const noexcept { return m_started; }

    // Leva o traço até point; devolve a parte da figura que mudou.
    std::optional<domain::PixelRect> moveTo(domain::Point point, double pressure = 1);

    [[nodiscard]] const domain::Document &preview() const noexcept { return m_preview; }

    // Guarda o traço no histórico. Depois disso o traço não muda mais.
    void finish();

private:
    std::optional<domain::PixelRect> paintArea(const domain::PixelRect &area);

    PictureHistory &m_history;
    Workers &m_workers;
    const domain::Selection *m_inside;
    domain::Document m_preview;
    domain::Layer m_before;
    domain::Layer m_live;
    std::optional<domain::PenStroke> m_stroke;
    std::optional<domain::PixelRect> m_started;
    bool m_finished = false;
};

} // namespace click::application
