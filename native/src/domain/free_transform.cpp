#include "domain/free_transform.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <utility>

namespace click::domain {

namespace {

// Onde o quadradinho fica na caixa: de 0 (esquerda, em cima) a 1 (direita, embaixo).
constexpr std::array<Point, transformHandles.size()> handlePlaces {{
    {.x = 0, .y = 0},
    {.x = 0.5, .y = 0},
    {.x = 1, .y = 0},
    {.x = 1, .y = 0.5},
    {.x = 1, .y = 1},
    {.x = 0.5, .y = 1},
    {.x = 0, .y = 1},
    {.x = 0, .y = 0.5},
}};

constexpr double middle = 0.5;

Point placeOf(TransformHandle handle) noexcept
{
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-constant-array-index): a tabela tem uma linha por
    // valor do enum
    return handlePlaces[std::to_underlying(handle)];
}

Point turned(Point vector, double angle)
{
    const double cos = std::cos(angle);
    const double sin = std::sin(angle);
    return {.x = vector.x * cos - vector.y * sin, .y = vector.x * sin + vector.y * cos};
}

double distance(Point a, Point b)
{
    return std::hypot(a.x - b.x, a.y - b.y);
}

double direction(Point vector)
{
    return std::atan2(vector.y, vector.x);
}

double signedLike(double size, double like)
{
    return like < 0 ? -size : size;
}

} // namespace

FreeTransform::FreeTransform(const Rect &box)
    : FreeTransform(box, {.center = box.center()})
{
}

FreeTransform::FreeTransform(const Rect &box, const Placement &placement)
    : m_box(box)
    , m_placement(placement)
{
    assert(box.width() > 0 && box.height() > 0);
}

bool FreeTransform::isIdentity() const noexcept
{
    return keepsPixels() && m_placement.center == m_box.center();
}

bool FreeTransform::keepsPixels() const noexcept
{
    return m_placement.scaleX == 1 && m_placement.scaleY == 1 && m_placement.angle == 0;
}

double FreeTransform::width() const noexcept
{
    return std::abs(m_box.width() * m_placement.scaleX);
}

double FreeTransform::height() const noexcept
{
    return std::abs(m_box.height() * m_placement.scaleY);
}

Point FreeTransform::toImage(Point local) const noexcept
{
    return place(local, m_placement);
}

Point FreeTransform::pointOf(TransformHandle handle) const noexcept
{
    const Point at = placeOf(handle);
    return toImage({.x = at.x * m_box.width(), .y = at.y * m_box.height()});
}

std::array<Point, 4> FreeTransform::corners() const noexcept
{
    return {toImage({}), toImage({.x = m_box.width(), .y = 0}),
        toImage({.x = m_box.width(), .y = m_box.height()}), toImage({.x = 0, .y = m_box.height()})};
}

Rect FreeTransform::bounds() const noexcept
{
    const auto points = corners();
    const auto [left, right] = std::ranges::minmax_element(points, {}, &Point::x);
    const auto [top, bottom] = std::ranges::minmax_element(points, {}, &Point::y);
    return {.left = left->x, .top = top->y, .right = right->x, .bottom = bottom->y};
}

Affine FreeTransform::matrix() const noexcept
{
    return matrixFrom({});
}

Affine FreeTransform::imageMatrix() const noexcept
{
    return matrixFrom(m_box.topLeft());
}

TransformGrip FreeTransform::gripAt(Point point, double reach) const noexcept
{
    const Point local = turned(point - m_placement.center, -m_placement.angle);
    const bool inside = std::abs(local.x) <= width() / 2 && std::abs(local.y) <= height() / 2;
    // o meio de uma caixa pequena continua livre para movê-la
    double best = inside ? std::min(reach, std::min(width(), height()) / 4) : reach;
    std::optional<TransformHandle> nearest;
    for (const TransformHandle handle : transformHandles) {
        const double away = distance(pointOf(handle), point);
        if (away <= best) {
            best = away;
            nearest = handle;
        }
    }
    if (nearest.has_value()) {
        return {.kind = GripKind::Scale, .handle = nearest};
    }
    return {.kind = inside ? GripKind::Move : GripKind::Rotate, .handle = std::nullopt};
}

void FreeTransform::startDrag(Point point, double reach) noexcept
{
    m_drag = Drag {.grip = gripAt(point, reach), .from = point, .start = m_placement};
}

void FreeTransform::drag(Point point, DragOptions options) noexcept
{
    if (!m_drag.has_value()) {
        return;
    }
    const Drag &drag = *m_drag;
    switch (drag.grip.kind) {
    case GripKind::Move: {
        Point delta = point - drag.from;
        if (options.constrain) {
            delta = std::abs(delta.x) > std::abs(delta.y) ? Point {.x = delta.x, .y = 0}
                                                          : Point {.x = 0, .y = delta.y};
        }
        // os pixels movidos continuam em pixels inteiros
        m_placement.center =
            drag.start.center + Point {.x = std::round(delta.x), .y = std::round(delta.y)};
        break;
    }
    case GripKind::Rotate: {
        const double turn =
            direction(point - drag.start.center) - direction(drag.from - drag.start.center);
        const double next = drag.start.angle + turn;
        m_placement.angle =
            options.constrain ? std::round(next / rotationStep) * rotationStep : next;
        break;
    }
    case GripKind::Scale:
        if (drag.grip.handle.has_value()) {
            scale(drag, *drag.grip.handle, point, options);
        }
        break;
    }
}

void FreeTransform::endDrag() noexcept
{
    m_drag.reset();
}

void FreeTransform::moveBy(Point delta) noexcept
{
    m_placement.center = m_placement.center + delta;
}

void FreeTransform::scale(
    const Drag &drag, TransformHandle handle, Point point, DragOptions options) noexcept
{
    const Point grabbed = placeOf(handle);
    const Point anchorPlace = options.fromCenter ? Point {.x = middle, .y = middle}
                                                 : Point {.x = 1 - grabbed.x, .y = 1 - grabbed.y};
    const Point anchor = place(
        {.x = anchorPlace.x * m_box.width(), .y = anchorPlace.y * m_box.height()}, drag.start);
    const Point reach = turned(point - anchor, -drag.start.angle);
    const bool onColumn = grabbed.x == middle;
    const bool onRow = grabbed.y == middle;
    double nextX =
        onColumn ? drag.start.scaleX : reach.x / (m_box.width() * (grabbed.x - anchorPlace.x));
    double nextY =
        onRow ? drag.start.scaleY : reach.y / (m_box.height() * (grabbed.y - anchorPlace.y));
    // um canto mantém a proporção, a não ser que peçam o contrário
    if (!onColumn && !onRow && !options.constrain) {
        const double factor =
            std::max(std::abs(nextX / drag.start.scaleX), std::abs(nextY / drag.start.scaleY));
        nextX = signedLike(std::abs(drag.start.scaleX) * factor, nextX);
        nextY = signedLike(std::abs(drag.start.scaleY) * factor, nextY);
    }
    // a caixa nunca fica mais fina que um pixel
    m_placement.scaleX = signedLike(std::max(std::abs(nextX), 1 / m_box.width()), nextX);
    m_placement.scaleY = signedLike(std::max(std::abs(nextY), 1 / m_box.height()), nextY);
    m_placement.angle = drag.start.angle;
    m_placement.center = anchor
        + turned({.x = m_placement.scaleX * m_box.width() * (middle - anchorPlace.x),
                     .y = m_placement.scaleY * m_box.height() * (middle - anchorPlace.y)},
            m_placement.angle);
}

Point FreeTransform::place(Point local, const Placement &placement) const noexcept
{
    return placement.center
        + turned({.x = (local.x - m_box.width() / 2) * placement.scaleX,
                     .y = (local.y - m_box.height() / 2) * placement.scaleY},
            placement.angle);
}

Affine FreeTransform::matrixFrom(Point origin) const noexcept
{
    const double cos = std::cos(m_placement.angle);
    const double sin = std::sin(m_placement.angle);
    const double a = cos * m_placement.scaleX;
    const double b = sin * m_placement.scaleX;
    const double c = -sin * m_placement.scaleY;
    const double d = cos * m_placement.scaleY;
    const Point center = origin + Point {.x = m_box.width() / 2, .y = m_box.height() / 2};
    return {.a = a,
        .b = b,
        .c = c,
        .d = d,
        .tx = m_placement.center.x - (a * center.x + c * center.y),
        .ty = m_placement.center.y - (b * center.x + d * center.y)};
}

} // namespace click::domain
