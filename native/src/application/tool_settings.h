#pragma once

#include "domain/color.h"
#include "domain/marks.h"
#include "domain/pen_stroke.h"

#include <array>
#include <cstdint>
#include <optional>

namespace click::application {

enum class Tool : std::uint8_t {
    Brush,
    Pencil,
    Eraser,
    // conta-gotas: pega a cor que a figura mostra
    Picker,
    // balde de tinta
    Fill,
    Gradient,
    Line,
    Rectangle,
    Ellipse,
    Text,
    // seleção em retângulo, em elipse e à mão livre
    Marquee,
    EllipseMarquee,
    Lasso,
    // a caixa do corte da figura
    Crop,
    // arrastar a camada ativa
    Move,
    // arrastar a figura pela vista e mudar o zoom com cliques
    Hand,
    Zoom,
};

// As ferramentas na ordem da barra, a do 1.x.
inline constexpr std::array toolOrder {
    Tool::Move,
    Tool::Marquee,
    Tool::EllipseMarquee,
    Tool::Lasso,
    Tool::Crop,
    Tool::Picker,
    Tool::Brush,
    Tool::Pencil,
    Tool::Eraser,
    Tool::Fill,
    Tool::Gradient,
    Tool::Text,
    Tool::Line,
    Tool::Rectangle,
    Tool::Ellipse,
    Tool::Hand,
    Tool::Zoom,
};

// A letra que escolhe a ferramenta.
[[nodiscard]] char keyOf(Tool tool) noexcept;

// As ferramentas que escolhem uma parte da figura em vez de pintar.
[[nodiscard]] constexpr bool selects(Tool tool) noexcept
{
    return tool == Tool::Marquee || tool == Tool::EllipseMarquee || tool == Tool::Lasso;
}

// A ferramenta que a letra key escolhe quando current é a escolhida: as que dividem a letra se
// revezam, como no 1.x. Vazia para letra de nenhuma ferramenta.
[[nodiscard]] std::optional<Tool> toolForKey(char key, Tool current) noexcept;

// A forma que a ferramenta desenha; vazia para a que não desenha forma.
[[nodiscard]] std::optional<domain::ShapeKind> shapeOf(Tool tool) noexcept;

// As cores prontas do painel de cores do 1.x.
inline constexpr std::array<domain::Rgba, 20> paletteColors {{
    {.r = 0x00, .g = 0x00, .b = 0x00, .a = 255},
    {.r = 0x7F, .g = 0x7F, .b = 0x7F, .a = 255},
    {.r = 0x88, .g = 0x00, .b = 0x15, .a = 255},
    {.r = 0xED, .g = 0x1C, .b = 0x24, .a = 255},
    {.r = 0xFF, .g = 0x7F, .b = 0x27, .a = 255},
    {.r = 0xFF, .g = 0xF2, .b = 0x00, .a = 255},
    {.r = 0x22, .g = 0xB1, .b = 0x4C, .a = 255},
    {.r = 0x00, .g = 0xA2, .b = 0xE8, .a = 255},
    {.r = 0x3F, .g = 0x48, .b = 0xCC, .a = 255},
    {.r = 0xA3, .g = 0x49, .b = 0xA4, .a = 255},
    {.r = 0xFF, .g = 0xFF, .b = 0xFF, .a = 255},
    {.r = 0xC3, .g = 0xC3, .b = 0xC3, .a = 255},
    {.r = 0xB9, .g = 0x7A, .b = 0x57, .a = 255},
    {.r = 0xFF, .g = 0xAE, .b = 0xC9, .a = 255},
    {.r = 0xFF, .g = 0xC9, .b = 0x0E, .a = 255},
    {.r = 0xEF, .g = 0xE4, .b = 0xB0, .a = 255},
    {.r = 0xB5, .g = 0xE6, .b = 0x1D, .a = 255},
    {.r = 0x99, .g = 0xD9, .b = 0xEA, .a = 255},
    {.r = 0x70, .g = 0x92, .b = 0xBE, .a = 255},
    {.r = 0xC8, .g = 0xBF, .b = 0xE7, .a = 255},
}};

// A ferramenta escolhida, as opções dela e as duas cores, iguais para todas as figuras. As cores
// são sempre opacas: a força com que a tinta entra é a opacidade da ferramenta.
class ToolSettings {
public:
    // As medidas do 1.x.
    static constexpr double minSize = 1;
    static constexpr double maxSize = 1000;
    static constexpr double minOpacity = 0.01;

    [[nodiscard]] Tool tool() const noexcept { return m_tool; }
    void setTool(Tool tool) noexcept { m_tool = tool; }

    [[nodiscard]] double size() const noexcept { return m_size; }
    void setSize(double size) noexcept;
    // Maior ou menor em passos de 15 %, como os colchetes do 1.x.
    void stepSize(int direction) noexcept;

    // De 0 (todo borrado) a 1 (borda nítida).
    [[nodiscard]] double hardness() const noexcept { return m_hardness; }
    void setHardness(double hardness) noexcept;
    // Um quarto de cada vez, como as chaves do 1.x.
    void stepHardness(int direction) noexcept;

    [[nodiscard]] double opacity() const noexcept { return m_opacity; }
    [[nodiscard]] bool usesOpacity() const noexcept;
    [[nodiscard]] bool picksWithAlt() const noexcept;
    void setOpacity(double opacity) noexcept;

    // O quanto uma cor pode se afastar da clicada e ainda receber o balde, de 0 a 255.
    [[nodiscard]] int tolerance() const noexcept { return m_tolerance; }
    void setTolerance(int tolerance) noexcept;

    // A da frente: com ela as ferramentas pintam.
    [[nodiscard]] domain::Rgba foreground() const noexcept { return m_foreground; }
    // A de fundo: a outra ponta do degradê.
    [[nodiscard]] domain::Rgba background() const noexcept { return m_background; }
    void setForeground(domain::Rgba color) noexcept;
    void setBackground(domain::Rgba color) noexcept;
    void swapColors() noexcept;
    // Preto na frente e branco no fundo.
    void resetColors() noexcept;

    // As formas cheias em vez de só a borda.
    [[nodiscard]] bool filled() const noexcept { return m_filled; }
    void setFilled(bool filled) noexcept { m_filled = filled; }

    // A caneta da ferramenta escolhida; vazia para a que não pinta.
    [[nodiscard]] std::optional<domain::Pen> pen() const noexcept;

private:
    Tool m_tool = Tool::Brush;
    double m_size = 12;
    double m_hardness = 0.8;
    double m_opacity = 1;
    int m_tolerance = 32;
    bool m_filled = false;
    domain::Rgba m_foreground {.r = 0, .g = 0, .b = 0, .a = 255};
    domain::Rgba m_background {.r = 255, .g = 255, .b = 255, .a = 255};
};

} // namespace click::application
