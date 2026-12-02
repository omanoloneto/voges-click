// Mede o motor com uma figura grande, sem tela: a mesma de benchmark/large_picture.dart
// do 1.x, uma montagem de fotos de 8192 × 8192 com 24 camadas.
//
//   bench_large_picture [lado]
#include "domain/blending.h"
#include "domain/compositor.h"
#include "domain/document.h"
#include "domain/numeric.h"
#include "domain/picture_limits.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <format>
#include <iostream>
#include <memory>
#include <numbers>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace click::domain;

namespace {

constexpr int defaultSide = 8192;
constexpr int layerCount = 24;
constexpr int circlesPerLayer = 12;
constexpr int dabSize = 400;
constexpr int dabCount = 60;
constexpr std::int64_t megabyte = std::int64_t {1024} * 1024;

using Clock = std::chrono::steady_clock;

double millisecondsSince(Clock::time_point start)
{
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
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

std::span<std::uint8_t> rowOf(RgbaImage &image, int y, int left, int right)
{
    return image.bytes().subspan((toSize(y) * toSize(image.width()) + toSize(left)) * bytesPerPixel,
        toSize(right - left) * bytesPerPixel);
}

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

// Uma pincelada macia: opaca no meio, some na borda.
RgbaImage softDab(int size)
{
    RgbaImage dab(size, size);
    const double radius = size / 2.0;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const double away = std::hypot(x + 0.5 - radius, y + 0.5 - radius) / radius;
            const auto alpha =
                static_cast<std::uint8_t>(std::lround(std::clamp(1 - away, 0.0, 1.0) * 255));
            dab.setPixel(x, y, {.r = 200, .g = 30, .b = 60, .a = alpha});
        }
    }
    return dab;
}

std::uint64_t sumOf(const RgbaImage &image)
{
    std::uint64_t sum = 0;
    for (const std::uint8_t byte : image.bytes()) {
        sum += byte;
    }
    return sum;
}

// A figura inteira, um tile de cada vez, como o canvas pede.
std::uint64_t compositeByTiles(const Document &document)
{
    std::uint64_t sum = 0;
    for (int top = 0; top < document.height(); top += tileSize) {
        for (int left = 0; left < document.width(); left += tileSize) {
            const PixelRect area {.left = left,
                .top = top,
                .right = std::min(left + tileSize, document.width()),
                .bottom = std::min(top + tileSize, document.height())};
            sum += sumOf(composite(document, area));
        }
    }
    return sum;
}

struct Dabbed {
    Document document;
    std::uint64_t sum = 0;
};

// O que um movimento do pincel custa: pinta a pincelada na camada e refaz só a área que mudou.
Dabbed dab(const Document &document, int layerId, const RgbaImage &ink, int centerX, int centerY)
{
    const auto found = std::ranges::find(document.layers(), layerId, &Layer::id);
    Layer layer = *found;
    const PixelRect inPicture {.left = centerX - ink.width() / 2,
        .top = centerY - ink.height() / 2,
        .right = centerX - ink.width() / 2 + ink.width(),
        .bottom = centerY - ink.height() / 2 + ink.height()};
    const PixelRect dirty =
        inPicture.intersected(layer.bounds())
            .intersected(
                {.left = 0, .top = 0, .right = document.width(), .bottom = document.height()});
    if (dirty.isEmpty()) {
        return {.document = document};
    }
    const PixelRect inLayer = dirty.translated(-layer.offsetX, -layer.offsetY);
    RgbaImage patch = layer.pixels.region(inLayer);
    for (int y = 0; y < patch.height(); ++y) {
        const std::size_t from = (toSize(y + dirty.top - inPicture.top) * toSize(ink.width())
                                     + toSize(dirty.left - inPicture.left))
            * bytesPerPixel;
        blendRow(BlendMode::Normal, 1,
            ink.bytes().subspan(from, toSize(patch.width()) * bytesPerPixel),
            rowOf(patch, y, 0, patch.width()));
    }
    layer.pixels = layer.pixels.patched(patch, inLayer.left, inLayer.top);
    Document next = document.replacing(layer);
    const std::uint64_t sum = sumOf(composite(next, dirty));
    return {.document = std::move(next), .sum = sum};
}

void report(std::string_view name, std::string_view numbers)
{
    std::cout << std::format("{:<52} {}\n", name, numbers);
}

std::string spread(std::vector<double> times)
{
    std::ranges::sort(times);
    double total = 0;
    for (const double time : times) {
        total += time;
    }
    const std::size_t high = (times.size() - 1) * 9 / 10;
    return std::format("{:8.2f} ms average, {:8.2f} at 90 %, {:8.2f} worst",
        total / static_cast<double>(times.size()), times[high], times.back());
}

int sideFrom(std::span<char *> arguments)
{
    if (arguments.size() < 2) {
        return defaultSide;
    }
    const std::string_view text(arguments[1]);
    int side = 0;
    const auto parsed =
        std::from_chars(std::to_address(text.begin()), std::to_address(text.end()), side);
    return parsed.ec == std::errc() && side >= tileSize && side <= maxPictureSide ? side : 0;
}

int run(int side)
{
    std::cout << std::format("picture {0} x {0}, {1} layers\n", side, layerCount);

    auto start = Clock::now();
    Document document = largePicture(side);
    std::size_t tiles = 0;
    for (const Layer &layer : document.layers()) {
        tiles += layer.pixels.tiles().size();
    }
    report("build the picture",
        std::format("{:8.0f} ms, {} tiles, {} MB", millisecondsSince(start), tiles,
            static_cast<std::int64_t>(tiles) * tileBytes / megabyte));

    std::uint64_t sum = 0;
    start = Clock::now();
    sum += compositeByTiles(document);
    const double whole = millisecondsSince(start);
    const double megapixels = static_cast<double>(side) * side / 1e6;
    report("composite the whole picture, tile by tile",
        std::format("{:8.0f} ms, {:.1f} megapixels a second", whole, megapixels / (whole / 1000)));

    // a terceira camada é uma das grandes; o traço ondula pelo meio dela, como o do 1.x
    const Layer &large = document.layers()[2];
    const int largeLayer = large.id;
    const double middleX = (large.bounds().left + large.bounds().right) / 2.0;
    const double middleY = (large.bounds().top + large.bounds().bottom) / 2.0;
    const double span = large.pixels.width() * 0.6;
    const RgbaImage ink = softDab(std::min(dabSize, side / 4));
    std::vector<double> times;
    times.reserve(dabCount);
    for (int i = 0; i <= dabCount; ++i) {
        const double along = static_cast<double>(i) / dabCount;
        const int x = static_cast<int>(std::lround(middleX + span * (along - 0.5)));
        const int y = static_cast<int>(
            std::lround(middleY + span / 6 * std::sin(along * std::numbers::pi * 4)));
        start = Clock::now();
        Dabbed dabbed = dab(document, largeLayer, ink, x, y);
        times.push_back(millisecondsSince(start));
        document = std::move(dabbed.document);
        sum += dabbed.sum;
    }
    report(std::format("brush dab of {} px on a large layer, {} dabs", ink.width(), times.size()),
        spread(times));

    // impede o compilador de jogar as contas fora
    std::cout << std::format("checksum {}\n", sum);
    return EXIT_SUCCESS;
}

} // namespace

int main(int argc, char **argv)
{
    try {
        const int side = sideFrom({argv, toSize(argc)});
        if (side == 0) {
            std::cerr << std::format(
                "usage: bench_large_picture [side from {} to {}]\n", tileSize, maxPictureSide);
            return EXIT_FAILURE;
        }
        return run(side);
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
