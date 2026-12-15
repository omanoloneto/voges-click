#include "domain/resampling.h"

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

} // namespace click::domain
