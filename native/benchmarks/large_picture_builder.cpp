#include "large_picture_builder.h"

#include "domain/blending.h"
#include "domain/numeric.h"
#include "domain/picture_limits.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <random>
#include <span>
#include <utility>
#include <vector>

namespace click::benchmarks {

namespace {

using namespace click::domain;

constexpr int circlesPerLayer = 12;

std::span<std::uint8_t> rowOf(RgbaImage &image, int y, int left, int right)
{
    return image.bytes().subspan((toSize(y) * toSize(image.width()) + toSize(left)) * bytesPerPixel,
        toSize(right - left) * bytesPerPixel);
}

// Os mesmos números em qualquer sistema: o mt19937 é definido pela norma, as distribuições não.
class Random {
public:
    [[nodiscard]] int below(int limit) { return static_cast<int>(m_engine() % toSize(limit)); }
    [[nodiscard]] double unit() { return static_cast<double>(m_engine()) / 4294967296.0; }
    [[nodiscard]] std::uint8_t byte() { return static_cast<std::uint8_t>(m_engine() & 0xFFU); }

private:
    // semente fixa: a figura tem de ser a mesma em toda medida
    // NOLINTNEXTLINE(bugprone-random-generator-seed,cert-msc32-c,cert-msc51-cpp)
    std::mt19937 m_engine {7};
};

void paintGradient(RgbaImage &image)
{
    constexpr Rgba from {.r = 0x2B, .g = 0x4A, .b = 0x6F, .a = 255};
    constexpr Rgba to {.r = 0xE8, .g = 0xC2, .b = 0x8A, .a = 255};
    const auto mixed = [](std::uint8_t a, std::uint8_t b, double amount) {
        return static_cast<std::uint8_t>(std::lround(a + (b - a) * amount));
    };
    const double longest = image.width() + image.height() - 2.0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const double amount = longest > 0 ? (x + y) / longest : 0;
            image.setPixel(x, y,
                {.r = mixed(from.r, to.r, amount),
                    .g = mixed(from.g, to.g, amount),
                    .b = mixed(from.b, to.b, amount),
                    .a = 255});
        }
    }
}

void paintCircle(RgbaImage &image, double centerX, double centerY, double radius, Rgba color)
{
    std::vector<std::uint8_t> ink(toSize(image.width()) * bytesPerPixel);
    for (std::size_t at = 0; at < ink.size(); at += bytesPerPixel) {
        ink[at] = color.r;
        ink[at + 1] = color.g;
        ink[at + 2] = color.b;
        ink[at + 3] = color.a;
    }
    const int top = std::max(0, static_cast<int>(std::ceil(centerY - radius)));
    const int bottom = std::min(image.height(), static_cast<int>(std::floor(centerY + radius)) + 1);
    for (int y = top; y < bottom; ++y) {
        const double reach =
            std::sqrt(std::max(0.0, radius * radius - (y - centerY) * (y - centerY)));
        const int left = std::max(0, static_cast<int>(std::ceil(centerX - reach)));
        const int right =
            std::min(image.width(), static_cast<int>(std::floor(centerX + reach)) + 1);
        if (left < right) {
            const std::span<const std::uint8_t> source(ink);
            blendRow(BlendMode::Normal, 1, source.first(toSize(right - left) * bytesPerPixel),
                rowOf(image, y, left, right));
        }
    }
}

TiledImage painted(int size, Random &random, bool opaque)
{
    RgbaImage image(size, size);
    if (opaque) {
        paintGradient(image);
    }
    for (int i = 0; i < circlesPerLayer; ++i) {
        const double x = random.unit() * size;
        const double y = random.unit() * size;
        const double radius = size * (0.05 + random.unit() * 0.2);
        paintCircle(image, x, y, radius,
            {.r = random.byte(), .g = random.byte(), .b = random.byte(), .a = 0x99});
    }
    return TiledImage::fromImage(image);
}

// Um fundo, três camadas com um quarto do tamanho dele e muitos pedaços menores.
} // namespace

Document largePicture(int side)
{
    Random random;
    std::vector<Layer> layers;
    for (int id = 1; id <= layerCount; ++id) {
        int size = side / 16 + random.below(side * 3 / 16);
        if (id == 1) {
            size = side;
        } else if (id <= 4) {
            size = side / 2;
        }
        Layer layer {.id = id,
            .name = id == 1 ? "Background" : std::format("Layer {}", id),
            .pixels = painted(size, random, id == 1)};
        layer.offsetX = random.below(side - size + 1);
        layer.offsetY = random.below(side - size + 1);
        layer.opacity = id % 5 == 0 ? 0.6 : 1;
        layer.blend = id % 8 == 0 ? BlendMode::Multiply : BlendMode::Normal;
        layers.push_back(std::move(layer));
    }
    return {side, side, std::move(layers)};
}

} // namespace click::benchmarks
