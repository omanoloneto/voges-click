#pragma once

#include "application/picture_history.h"
#include "application/workers.h"
#include "domain/document.h"
#include "domain/marks.h"
#include "domain/pixel_rect.h"
#include "domain/selection.h"

#include <optional>
#include <variant>

namespace click::application {

using Mark = std::variant<domain::ShapeMark, domain::GradientMark>;

// Uma arrastada de forma ou de degradê na camada ativa. Cada movimento troca a marca inteira por
// outra, com o fim novo; preview() é a figura com ela, e finish() a guarda como um passo do
// desfazer. Como o traço: só numa camada visível, dentro da figura, e a camada cresce até cobrir
// a figura toda.
class MarkDrag {
public:
    // history, workers e inside precisam viver mais que a arrastada. Com inside, a tinta só fica
    // dentro da seleção.
    MarkDrag(PictureHistory &history, Workers &workers, const Mark &mark,
        const domain::Selection *inside = nullptr);

    // Falso quando a camada ativa está escondida: nada é pintado.
    [[nodiscard]] bool paints() const noexcept { return m_paints; }

    // Troca a marca; devolve a parte da figura que mudou.
    std::optional<domain::PixelRect> update(const Mark &mark);

    [[nodiscard]] const domain::Document &preview() const noexcept { return m_preview; }

    // Guarda a marca no histórico, se ela pinta algo; devolve se guardou.
    bool finish();

private:
    PictureHistory &m_history;
    Workers &m_workers;
    const domain::Selection *m_inside;
    domain::Document m_preview;
    domain::Layer m_before;
    domain::Layer m_live;
    Mark m_mark;
    bool m_paints = false;
    bool m_finished = false;
};

} // namespace click::application
