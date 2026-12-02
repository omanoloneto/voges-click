#pragma once

#include "domain/geometry.h"

#include <array>
#include <cstdint>
#include <numbers>
#include <optional>

namespace click::domain {

// Os oito quadradinhos em volta da caixa, a partir do canto de cima à esquerda, no sentido horário.
enum class TransformHandle : std::uint8_t {
    TopLeft,
    Top,
    TopRight,
    Right,
    BottomRight,
    Bottom,
    BottomLeft,
    Left,
};

inline constexpr std::array transformHandles {
    TransformHandle::TopLeft,
    TransformHandle::Top,
    TransformHandle::TopRight,
    TransformHandle::Right,
    TransformHandle::BottomRight,
    TransformHandle::Bottom,
    TransformHandle::BottomLeft,
    TransformHandle::Left,
};

enum class GripKind : std::uint8_t {
    Move,
    Rotate,
    Scale,
};

// O que um arrasto que começa num ponto faz; handle só existe quando ele estica.
struct TransformGrip {
    GripKind kind = GripKind::Move;
    std::optional<TransformHandle> handle;
};

// Onde a caixa está agora.
struct Placement {
    Point center;
    // negativo quando a caixa está espelhada
    double scaleX = 1;
    double scaleY = 1;
    // no sentido horário, em radianos
    double angle = 0;

    friend bool operator==(const Placement &, const Placement &) = default;
};

struct DragOptions {
    // anda num eixo só, gira de 15 em 15 graus e deixa um canto mudar a proporção
    bool constrain = false;
    // estica em volta do meio em vez do lado oposto
    bool fromCenter = false;
};

// Uma caixa de pixels sendo movida, esticada e girada em volta do seu meio,
// antes de o resultado ser pintado. Em pixels da figura.
class FreeTransform {
public:
    static constexpr double rotationStep = std::numbers::pi / 12;

    // box é onde os pixels estavam; não pode ser vazia.
    explicit FreeTransform(const Rect &box);
    FreeTransform(const Rect &box, const Placement &placement);

    [[nodiscard]] const Rect &box() const noexcept { return m_box; }
    [[nodiscard]] const Placement &placement() const noexcept { return m_placement; }

    [[nodiscard]] bool isIdentity() const noexcept;
    // Só mudou de lugar: os pixels podem ser copiados como estão.
    [[nodiscard]] bool keepsPixels() const noexcept;
    [[nodiscard]] bool isDragging() const noexcept { return m_drag.has_value(); }

    [[nodiscard]] double width() const noexcept;
    [[nodiscard]] double height() const noexcept;

    // Leva um ponto da caixa, contado do canto de cima à esquerda dela, aonde ele está agora.
    [[nodiscard]] Point toImage(Point local) const noexcept;
    [[nodiscard]] Point pointOf(TransformHandle handle) const noexcept;
    // No sentido horário a partir do que era o canto de cima à esquerda.
    [[nodiscard]] std::array<Point, 4> corners() const noexcept;
    // A caixa em pé que contém a girada.
    [[nodiscard]] Rect bounds() const noexcept;

    // Leva os pixels da caixa, contados do canto dela, aonde estão agora.
    [[nodiscard]] Affine matrix() const noexcept;
    // Leva junto com a caixa qualquer coisa que estava na figura.
    [[nodiscard]] Affine imageMatrix() const noexcept;

    // O que um arrasto a partir de point faria. reach é a distância até onde um quadradinho ainda
    // é pego.
    [[nodiscard]] TransformGrip gripAt(Point point, double reach) const noexcept;

    void startDrag(Point point, double reach) noexcept;
    // Sem um startDrag antes, não faz nada.
    void drag(Point point, DragOptions options = {}) noexcept;
    void endDrag() noexcept;

    void moveBy(Point delta) noexcept;

private:
    struct Drag {
        TransformGrip grip;
        Point from;
        Placement start;
    };

    void scale(const Drag &drag, TransformHandle handle, Point point, DragOptions options) noexcept;
    [[nodiscard]] Point place(Point local, const Placement &placement) const noexcept;
    [[nodiscard]] Affine matrixFrom(Point origin) const noexcept;

    Rect m_box;
    Placement m_placement;
    std::optional<Drag> m_drag;
};

} // namespace click::domain
