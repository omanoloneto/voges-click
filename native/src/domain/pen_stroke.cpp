#include "domain/pen_stroke.h"

#include "domain/blending.h"
#include "domain/numeric.h"
#include "domain/picture_limits.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <utility>

namespace click::domain {

namespace {

// abaixo disso o borrão não aparece, como no 1.x
constexpr double smallestBlur = 0.2;
// a partir daqui o Skia troca a gaussiana por três médias seguidas, como o SVG
constexpr double boxBlurFrom = 2.0;
// Com borrão largo, a cobertura e o borrão rodam numa grade reduzida, em que o
// borrão fica com sigma perto disso, e voltam ao tamanho por interpolação: um
// borrão de sigma 100 apaga qualquer detalhe menor que a grade.
constexpr double reducedSigma = 12.0;

// A parte de um pixel quadrado que fica dentro de uma borda reta a inside
// pixels do centro dele, com a borda virada na direção (dx, dy): é a área
// exata, como no anti-aliasing do Skia, e não uma rampa reta.
double edgeCoverage(double inside, double dx, double dy)
{
    double wide = std::abs(dx);
    double narrow = std::abs(dy);
    const double length = std::hypot(wide, narrow);
    if (length == 0) {
        return std::clamp(inside + 0.5, 0.0, 1.0);
    }
    wide /= length;
    narrow /= length;
    if (narrow > wide) {
        std::swap(wide, narrow);
    }
    const double outer = (wide + narrow) / 2;
    const double inner = (wide - narrow) / 2;
    if (inside <= -outer) {
        return 0;
    }
    if (inside >= outer) {
        return 1;
    }
    if (inside < -inner) {
        const double reach = inside + outer;
        return reach * reach / (2 * wide * narrow);
    }
    if (inside > inner) {
        const double reach = outer - inside;
        return 1 - reach * reach / (2 * wide * narrow);
    }
    return 0.5 + inside / wide;
}

// A distância de point ao segmento, de onde nele ela é medida e quanto do
// caminho de from a to isso é, de 0 a 1.
struct Nearest {
    double distance = 0;
    Point at;
    double along = 0;
};

Nearest nearestOnSegment(Point point, Point from, Point to)
{
    const double dx = to.x - from.x;
    const double dy = to.y - from.y;
    const double length = dx * dx + dy * dy;
    double along = 0;
    if (length > 0) {
        along = std::clamp(((point.x - from.x) * dx + (point.y - from.y) * dy) / length, 0.0, 1.0);
    }
    const Point at {.x = from.x + along * dx, .y = from.y + along * dy};
    return {.distance = std::hypot(point.x - at.x, point.y - at.y), .at = at, .along = along};
}

// Uma média de window amostras ao longo de uma linha, com shift deslocando a
// janela para a esquerda; fora da linha é zero.
void boxPass(std::span<const float> source, std::span<float> target, int window, int shift)
{
    const int length = toInt(source.size());
    const int before = window / 2 + shift;
    double sum = 0;
    // a janela do primeiro pixel vai de -before a window - before - 1
    for (int at = -before; at < window - before; ++at) {
        if (at >= 0 && at < length) {
            sum += source[toSize(at)];
        }
    }
    for (int at = 0; at < length; ++at) {
        target[toSize(at)] = static_cast<float>(sum / window);
        const int leaving = at - before;
        const int entering = at - before + window;
        if (leaving >= 0 && leaving < length) {
            sum -= source[toSize(leaving)];
        }
        if (entering >= 0 && entering < length) {
            sum += source[toSize(entering)];
        }
    }
}

// O borrão do SVG para sigma >= 2: três médias de largura d quando d é ímpar;
// quando é par, duas de d deslocadas meio pixel para cada lado e uma de d + 1.
void boxBlurLine(std::span<float> line, std::span<float> scratch, double sigma)
{
    const int window =
        static_cast<int>(std::floor(sigma * 3 * std::sqrt(2 * std::numbers::pi) / 4 + 0.5));
    if (window % 2 == 1) {
        boxPass(line, scratch, window, 0);
        boxPass(scratch, line, window, 0);
        boxPass(line, scratch, window, 0);
    } else {
        boxPass(line, scratch, window, 0);
        boxPass(scratch, line, window, -1);
        boxPass(line, scratch, window + 1, 0);
    }
    std::ranges::copy(scratch, line.begin());
}

void gaussianLine(std::span<float> line, std::span<float> scratch, double sigma)
{
    const int radius = static_cast<int>(std::ceil(3 * sigma));
    std::vector<double> kernel(toSize(radius * 2 + 1));
    double total = 0;
    for (int at = -radius; at <= radius; ++at) {
        const double weight = std::exp(-(at * at) / (2 * sigma * sigma));
        kernel[toSize(at + radius)] = weight;
        total += weight;
    }
    const int length = toInt(line.size());
    for (int at = 0; at < length; ++at) {
        double sum = 0;
        for (int offset = -radius; offset <= radius; ++offset) {
            const int from = at + offset;
            if (from >= 0 && from < length) {
                sum += line[toSize(from)] * kernel[toSize(offset + radius)];
            }
        }
        scratch[toSize(at)] = static_cast<float>(sum / total);
    }
    std::ranges::copy(scratch, line.begin());
}

void blurLine(std::span<float> line, std::span<float> scratch, double sigma)
{
    if (sigma >= boxBlurFrom) {
        boxBlurLine(line, scratch, sigma);
    } else {
        gaussianLine(line, scratch, sigma);
    }
}

// Até onde o borrão leva a tinta, em pixels.
int blurReach(double sigma)
{
    if (sigma < smallestBlur) {
        return 0;
    }
    if (sigma < boxBlurFrom) {
        return static_cast<int>(std::ceil(3 * sigma));
    }
    const int window =
        static_cast<int>(std::floor(sigma * 3 * std::sqrt(2 * std::numbers::pi) / 4 + 0.5));
    return (window + 2) * 3 / 2;
}

void blur(std::vector<float> &mask, int width, int height, double sigma)
{
    const std::size_t longest = toSize(std::max(width, height));
    std::vector<float> line(longest);
    std::vector<float> scratch(longest);
    for (int y = 0; y < height; ++y) {
        const auto row = std::span(mask).subspan(toSize(y) * toSize(width), toSize(width));
        blurLine(row, std::span(scratch).first(toSize(width)), sigma);
    }
    for (int x = 0; x < width; ++x) {
        const auto column = std::span(line).first(toSize(height));
        for (int y = 0; y < height; ++y) {
            column[toSize(y)] = mask[toSize(y) * toSize(width) + toSize(x)];
        }
        blurLine(column, std::span(scratch).first(toSize(height)), sigma);
        for (int y = 0; y < height; ++y) {
            mask[toSize(y) * toSize(width) + toSize(x)] = column[toSize(y)];
        }
    }
}

} // namespace

PenStroke::PenStroke(const Pen &pen, Point start, double pressure)
    : m_pen(pen)
    , m_points {start}
    , m_pressures {std::clamp(pressure, 0.0, 1.0)}
    , m_box {.left = start.x, .top = start.y, .right = start.x, .bottom = start.y}
{
    assert(pen.width > 0);
    if (m_pen.kind == PenKind::Pencil) {
        m_pen.hardness = 1;
    }
}

PixelRect PenStroke::add(Point point, double pressure)
{
    const Point last = m_points.back();
    if (point == last) {
        return {};
    }
    m_points.push_back(point);
    m_pressures.push_back(std::clamp(pressure, 0.0, 1.0));
    m_box = {.left = std::min(m_box.left, point.x),
        .top = std::min(m_box.top, point.y),
        .right = std::max(m_box.right, point.x),
        .bottom = std::max(m_box.bottom, point.y)};
    // o primeiro movimento apaga a bolinha do começo, que era maior que a ponta do traço
    if (m_points.size() == 2) {
        return bounds();
    }
    return around(std::min(last.x, point.x), std::min(last.y, point.y), std::max(last.x, point.x),
        std::max(last.y, point.y));
}

PixelRect PenStroke::bounds() const noexcept
{
    return around(m_box.left, m_box.top, m_box.right, m_box.bottom);
}

double PenStroke::blurSigma() const noexcept
{
    return m_pen.kind == PenKind::Pencil ? 0 : m_pen.width * (1 - m_pen.hardness) / 4;
}

double PenStroke::spread() const noexcept
{
    return m_pen.width / 2 + 3 * blurSigma() + 1;
}

PixelRect PenStroke::around(double left, double top, double right, double bottom) const
{
    const double reach = spread();
    return {.left = static_cast<int>(std::floor(left - reach)),
        .top = static_cast<int>(std::floor(top - reach)),
        .right = static_cast<int>(std::ceil(right + reach)) + 1,
        .bottom = static_cast<int>(std::ceil(bottom + reach)) + 1};
}

int PenStroke::scale() const noexcept
{
    return std::max(1, static_cast<int>(std::floor(blurSigma() / reducedSigma)));
}

void PenStroke::coverInto(std::vector<float> &mask, const PixelRect &grid, int scale) const
{
    const double radius = m_pen.width / 2 / scale;
    const bool smooth = m_pen.kind != PenKind::Pencil;
    const auto pressure = [this](std::size_t at) { return m_pressures[at]; };
    const auto width = toSize(grid.width());
    const auto toGrid = [scale](Point point) {
        return Point {.x = point.x / scale, .y = point.y / scale};
    };
    // a cobertura de um pixel da grade, a away do caminho, com a borda na
    // direção (dx, dy), onde a pressão é force
    const auto cover = [smooth, radius](double away, double dx, double dy, double force) {
        const double reach = radius * force;
        if (smooth) {
            return edgeCoverage(reach - away, dx, dy) * force;
        }
        return away < reach ? force : 0.0;
    };
    const auto keep = [&mask, &grid, width](int x, int y, double value) {
        float &cell = mask[toSize(y - grid.top) * width + toSize(x - grid.left)];
        cell = std::max(cell, static_cast<float>(value));
    };
    // a caixa da grade que uma forma de left a right, top a bottom pode tocar
    const auto boxOf = [&grid, radius](double left, double top, double right, double bottom) {
        return PixelRect {.left = static_cast<int>(std::floor(left - radius - 1)),
            .top = static_cast<int>(std::floor(top - radius - 1)),
            .right = static_cast<int>(std::ceil(right + radius + 1)),
            .bottom = static_cast<int>(std::ceil(bottom + radius + 1))}
            .intersected(grid);
    };

    if (m_points.size() == 1) {
        const Point center = toGrid(m_points.front());
        // o lápis fino faz um quadradinho, não uma bolinha
        const bool square = !smooth && m_pen.width <= 2;
        const PixelRect box = boxOf(center.x, center.y, center.x, center.y);
        for (int y = box.top; y < box.bottom; ++y) {
            for (int x = box.left; x < box.right; ++x) {
                const double dx = x + 0.5 - center.x;
                const double dy = y + 0.5 - center.y;
                const double away =
                    square ? std::max(std::abs(dx), std::abs(dy)) : std::hypot(dx, dy);
                keep(x, y, cover(away, dx, dy, pressure(0)));
            }
        }
        return;
    }
    // cada pedaço do caminho é uma cápsula; a união delas é o traço
    for (std::size_t at = 0; at + 1 < m_points.size(); ++at) {
        const Point from = toGrid(m_points[at]);
        const Point to = toGrid(m_points[at + 1]);
        const PixelRect box = boxOf(std::min(from.x, to.x), std::min(from.y, to.y),
            std::max(from.x, to.x), std::max(from.y, to.y));
        for (int y = box.top; y < box.bottom; ++y) {
            for (int x = box.left; x < box.right; ++x) {
                const Point pixel {.x = x + 0.5, .y = y + 0.5};
                const Nearest nearest = nearestOnSegment(pixel, from, to);
                const double force =
                    pressure(at) + (pressure(at + 1) - pressure(at)) * nearest.along;
                keep(x, y,
                    cover(nearest.distance, pixel.x - nearest.at.x, pixel.y - nearest.at.y, force));
            }
        }
    }
}

void PenStroke::paint(RgbaImage &pixels, int left, int top, const PixelRect &area) const
{
    const PixelRect target = area.intersected(bounds()).intersected({.left = left,
        .top = top,
        .right = left + pixels.width(),
        .bottom = top + pixels.height()});
    if (target.isEmpty()) {
        return;
    }
    const double sigma = blurSigma();
    const int step = scale();
    const double gridSigma = sigma / step;
    // o borrão de target precisa da cobertura de um pouco além dela, e a
    // interpolação de uma célula a mais de cada lado
    const int reach = blurReach(gridSigma) + 1;
    const auto down = [step](int value) {
        return static_cast<int>(std::floor(static_cast<double>(value) / step));
    };
    const PixelRect grid {.left = down(target.left) - reach,
        .top = down(target.top) - reach,
        .right = down(target.right - 1) + 1 + reach,
        .bottom = down(target.bottom - 1) + 1 + reach};
    std::vector<float> mask(toSize(grid.width()) * toSize(grid.height()));
    coverInto(mask, grid, step);
    if (sigma >= smallestBlur) {
        blur(mask, grid.width(), grid.height(), gridSigma);
    }
    // a cobertura no centro de um pixel da figura, lida da grade
    const auto strengthAt = [&mask, &grid, step](int x, int y) {
        const auto cell = [&mask, &grid](int gx, int gy) {
            return static_cast<double>(
                mask[toSize(gy - grid.top) * toSize(grid.width()) + toSize(gx - grid.left)]);
        };
        if (step == 1) {
            return cell(x, y);
        }
        const double gx = (x + 0.5) / step - 0.5;
        const double gy = (y + 0.5) / step - 0.5;
        const int x0 = static_cast<int>(std::floor(gx));
        const int y0 = static_cast<int>(std::floor(gy));
        const double fx = gx - x0;
        const double fy = gy - y0;
        return (cell(x0, y0) * (1 - fx) + cell(x0 + 1, y0) * fx) * (1 - fy)
            + (cell(x0, y0 + 1) * (1 - fx) + cell(x0 + 1, y0 + 1) * fx) * fy;
    };

    const auto bytes = pixels.bytes();
    std::vector<std::uint8_t> ink(toSize(target.width()) * bytesPerPixel);
    for (int y = target.top; y < target.bottom; ++y) {
        const std::size_t pixelRow =
            (toSize(y - top) * toSize(pixels.width()) + toSize(target.left - left)) * bytesPerPixel;
        const auto row = bytes.subspan(pixelRow, ink.size());
        for (int x = target.left; x < target.right; ++x) {
            const double strength = strengthAt(x, y) * (m_pen.color.a / 255.0);
            const std::size_t at = toSize(x - target.left) * bytesPerPixel;
            if (m_pen.kind == PenKind::Eraser) {
                row[at + 3] = static_cast<std::uint8_t>(std::lround(row[at + 3] * (1 - strength)));
                continue;
            }
            ink[at] = m_pen.color.r;
            ink[at + 1] = m_pen.color.g;
            ink[at + 2] = m_pen.color.b;
            ink[at + 3] = static_cast<std::uint8_t>(std::lround(strength * 255));
        }
        if (m_pen.kind != PenKind::Eraser) {
            blendRow(BlendMode::Normal, 1, ink, row);
        }
    }
}

} // namespace click::domain
