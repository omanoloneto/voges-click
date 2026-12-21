// Mede o motor com uma figura grande, sem tela: a mesma de benchmark/large_picture.dart
// do 1.x, uma montagem de fotos de 8192 × 8192 com 24 camadas.
//
//   bench_large_picture [lado]
#include "domain/blending.h"
#include "domain/compositor.h"
#include "domain/document.h"
#include "domain/numeric.h"
#include "domain/picture_limits.h"
#include "large_picture_builder.h"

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
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace click::domain;
using click::benchmarks::largePicture;
using click::benchmarks::layerCount;

namespace {

constexpr int defaultSide = 8192;
constexpr int dabSize = 400;
constexpr int dabCount = 60;
constexpr std::int64_t megabyte = std::int64_t {1024} * 1024;

using Clock = std::chrono::steady_clock;

double millisecondsSince(Clock::time_point start)
{
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

std::span<std::uint8_t> rowOf(RgbaImage &image, int y, int left, int right)
{
    return image.bytes().subspan((toSize(y) * toSize(image.width()) + toSize(left)) * bytesPerPixel,
        toSize(right - left) * bytesPerPixel);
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
    std::set<const Tile *> distinct;
    for (const Layer &layer : document.layers()) {
        const auto placed = layer.pixels.tiles();
        tiles += placed.size();
        distinct.insert(placed.begin(), placed.end());
    }
    report("build the picture",
        std::format("{:8.0f} ms, {} tiles, {} distinct, {} MB", millisecondsSince(start), tiles,
            distinct.size(), static_cast<std::int64_t>(distinct.size()) * tileBytes / megabyte));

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
