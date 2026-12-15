#include "domain/resampling.h"

#include "domain/blending.h"
#include "domain/numeric.h"
#include "domain/picture_limits.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace click::domain {

namespace {

// Os pixels de entrada que pesam num de saída, e quanto cada um pesa.
struct Taps {
    int first = 0;
    std::vector<float> weights;
};

// Um filtro em triângulo que cobre um pixel de saída: vira o bilinear ao aumentar e a média da
// área ao diminuir.
std::vector<Taps> tapsFor(int from, int to)
{
    const double scale = static_cast<double>(from) / to;
    const double support = std::max(1.0, scale);
    std::vector<Taps> taps(toSize(to));
    for (int out = 0; out < to; ++out) {
        const double center = (out + 0.5) * scale;
        const int first = std::max(0, static_cast<int>(std::floor(center - support)));
        const int last = std::min(from - 1, static_cast<int>(std::ceil(center + support)));
        Taps &tap = taps[toSize(out)];
        tap.first = first;
        double total = 0;
        for (int in = first; in <= last; ++in) {
            const double weight = std::max(0.0, 1 - std::abs(in + 0.5 - center) / support);
            tap.weights.push_back(static_cast<float>(weight));
            total += weight;
        }
        if (total <= 0) {
            // longe de tudo: o pixel mais perto
            tap.first = std::clamp(static_cast<int>(center), 0, from - 1);
            tap.weights.assign(1, 1);
            continue;
        }
        for (float &weight : tap.weights) {
            weight = static_cast<float>(weight / total);
        }
    }
    return taps;
}

// Um pixel pré-multiplicado em conta.
struct Mix {
    float r = 0;
    float g = 0;
    float b = 0;
    float a = 0;
};

std::uint8_t byte(float value)
{
    return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0F, 255.0F)));
}

} // namespace

RgbaImage scaled(const RgbaImage &image, int width, int height)
{
    RgbaImage out(width, height);
    if (image.width() == width && image.height() == height) {
        out = image;
        return out;
    }
    const std::vector<Taps> columns = tapsFor(image.width(), width);
    const std::vector<Taps> rows = tapsFor(image.height(), height);
    // uma linha de entrada já misturada na vertical, pré-multiplicada
    std::vector<Mix> line(toSize(image.width()));
    for (int y = 0; y < height; ++y) {
        std::ranges::fill(line, Mix {});
        const Taps &row = rows[toSize(y)];
        for (std::size_t tap = 0; tap < row.weights.size(); ++tap) {
            const int source = row.first + static_cast<int>(tap);
            const float weight = row.weights[tap];
            for (int x = 0; x < image.width(); ++x) {
                const Rgba pixel = image.pixel(x, source);
                const float alpha = static_cast<float>(pixel.a) * weight;
                Mix &sum = line[toSize(x)];
                sum.r += static_cast<float>(pixel.r) * alpha;
                sum.g += static_cast<float>(pixel.g) * alpha;
                sum.b += static_cast<float>(pixel.b) * alpha;
                sum.a += alpha;
            }
        }
        for (int x = 0; x < width; ++x) {
            const Taps &column = columns[toSize(x)];
            Mix sum;
            for (std::size_t tap = 0; tap < column.weights.size(); ++tap) {
                const Mix &from = line[toSize(column.first) + tap];
                const float weight = column.weights[tap];
                sum.r += from.r * weight;
                sum.g += from.g * weight;
                sum.b += from.b * weight;
                sum.a += from.a * weight;
            }
            if (sum.a <= 0) {
                continue;
            }
            out.setPixel(x, y,
                {.r = byte(sum.r / sum.a),
                    .g = byte(sum.g / sum.a),
                    .b = byte(sum.b / sum.a),
                    .a = byte(sum.a)});
        }
    }
    return out;
}

RgbaImage turned(const RgbaImage &image, Turn turn)
{
    const int width = image.width();
    const int height = image.height();
    const bool sideways = turn == Turn::Left || turn == Turn::Right;
    RgbaImage out(sideways ? height : width, sideways ? width : height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const Rgba pixel = image.pixel(x, y);
            switch (turn) {
            case Turn::Right:
                out.setPixel(height - 1 - y, x, pixel);
                break;
            case Turn::Left:
                out.setPixel(y, width - 1 - x, pixel);
                break;
            case Turn::FlipHorizontal:
                out.setPixel(width - 1 - x, y, pixel);
                break;
            case Turn::FlipVertical:
                out.setPixel(x, height - 1 - y, pixel);
                break;
            }
        }
    }
    return out;
}

std::optional<Affine> inverted(const Affine &matrix) noexcept
{
    const double determinant = matrix.a * matrix.d - matrix.b * matrix.c;
    if (std::abs(determinant) < 1e-12) {
        return std::nullopt;
    }
    const double a = matrix.d / determinant;
    const double b = -matrix.b / determinant;
    const double c = -matrix.c / determinant;
    const double d = matrix.a / determinant;
    return Affine {.a = a,
        .b = b,
        .c = c,
        .d = d,
        .tx = -(a * matrix.tx + c * matrix.ty),
        .ty = -(b * matrix.tx + d * matrix.ty)};
}

namespace {

// O pixel (x, y) da peça, transparente fora dela, pré-multiplicado.
Mix premultipliedAt(const RgbaImage &piece, int x, int y)
{
    if (x < 0 || y < 0 || x >= piece.width() || y >= piece.height()) {
        return {};
    }
    const Rgba pixel = piece.pixel(x, y);
    const auto alpha = static_cast<float>(pixel.a);
    return {.r = static_cast<float>(pixel.r) * alpha,
        .g = static_cast<float>(pixel.g) * alpha,
        .b = static_cast<float>(pixel.b) * alpha,
        .a = alpha};
}

Rgba sampled(const RgbaImage &piece, Point at, bool smooth)
{
    Mix mix;
    if (smooth) {
        // os quatro vizinhos em volta do ponto, contados dos meios dos pixels
        const double fx = at.x - 0.5;
        const double fy = at.y - 0.5;
        const auto x0 = static_cast<int>(std::floor(fx));
        const auto y0 = static_cast<int>(std::floor(fy));
        const auto wx = static_cast<float>(fx - x0);
        const auto wy = static_cast<float>(fy - y0);
        const auto add = [&mix](const Mix &corner, float weight) {
            mix.r += corner.r * weight;
            mix.g += corner.g * weight;
            mix.b += corner.b * weight;
            mix.a += corner.a * weight;
        };
        add(premultipliedAt(piece, x0, y0), (1 - wx) * (1 - wy));
        add(premultipliedAt(piece, x0 + 1, y0), wx * (1 - wy));
        add(premultipliedAt(piece, x0, y0 + 1), (1 - wx) * wy);
        add(premultipliedAt(piece, x0 + 1, y0 + 1), wx * wy);
    } else {
        mix = premultipliedAt(
            piece, static_cast<int>(std::floor(at.x)), static_cast<int>(std::floor(at.y)));
    }
    if (mix.a <= 0) {
        return {};
    }
    return {.r = byte(mix.r / mix.a),
        .g = byte(mix.g / mix.a),
        .b = byte(mix.b / mix.a),
        .a = byte(mix.a)};
}

} // namespace

void drawTransformed(RgbaImage &pixels, int left, int top, const PixelRect &area,
    const RgbaImage &piece, const Affine &matrix, bool smooth)
{
    const std::optional<Affine> back = inverted(matrix);
    const PixelRect inside = area.intersected({.left = left,
        .top = top,
        .right = left + pixels.width(),
        .bottom = top + pixels.height()});
    if (!back.has_value() || inside.isEmpty()) {
        return;
    }
    std::vector<std::uint8_t> row(toSize(inside.width()) * bytesPerPixel);
    for (int y = inside.top; y < inside.bottom; ++y) {
        for (int x = inside.left; x < inside.right; ++x) {
            const Rgba color = sampled(piece, back->map({.x = x + 0.5, .y = y + 0.5}), smooth);
            const std::size_t at = toSize(x - inside.left) * bytesPerPixel;
            row[at] = color.r;
            row[at + 1] = color.g;
            row[at + 2] = color.b;
            row[at + 3] = color.a;
        }
        const std::size_t to =
            (toSize(y - top) * toSize(pixels.width()) + toSize(inside.left - left)) * bytesPerPixel;
        blendRow(BlendMode::Normal, 1, row, pixels.bytes().subspan(to, row.size()));
    }
}

} // namespace click::domain
