#include "domain/color_matrix.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>

namespace click::domain {

namespace {

// pesos de luminância do Rec. 709
constexpr double red = 0.2126;
constexpr double green = 0.7152;
constexpr double blue = 0.0722;

constexpr std::size_t columns = 5;
constexpr std::size_t rows = 4;

std::uint8_t toChannel(double value)
{
    return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0, 255.0)));
}

} // namespace

ColorMatrix brightnessMatrix(double amount)
{
    const double shift = 255 * amount;
    return {
        1,
        0,
        0,
        0,
        shift, //
        0,
        1,
        0,
        0,
        shift, //
        0,
        0,
        1,
        0,
        shift, //
        0,
        0,
        0,
        1,
        0, //
    };
}

ColorMatrix contrastMatrix(double amount)
{
    const double scale = 1 + amount;
    const double shift = 127.5 * (1 - scale);
    return {
        scale,
        0,
        0,
        0,
        shift, //
        0,
        scale,
        0,
        0,
        shift, //
        0,
        0,
        scale,
        0,
        shift, //
        0,
        0,
        0,
        1,
        0, //
    };
}

ColorMatrix saturationMatrix(double amount)
{
    const double s = 1 + amount;
    const double r = red * (1 - s);
    const double g = green * (1 - s);
    const double b = blue * (1 - s);
    return {
        r + s,
        g,
        b,
        0,
        0, //
        r,
        g + s,
        b,
        0,
        0, //
        r,
        g,
        b + s,
        0,
        0, //
        0,
        0,
        0,
        1,
        0, //
    };
}

ColorMatrix hueMatrix(double degrees)
{
    const double angle = degrees * std::numbers::pi / 180;
    const double c = std::cos(angle);
    const double s = std::sin(angle);
    return {
        red + c * (1 - red) - s * red,
        green - c * green - s * green,
        blue - c * blue + s * (1 - blue),
        0,
        0, //
        red - c * red + s * 0.143,
        green + c * (1 - green) + s * 0.140,
        blue - c * blue - s * 0.283,
        0,
        0, //
        red - c * red - s * (1 - red),
        green - c * green + s * green,
        blue + c * (1 - blue) + s * blue,
        0,
        0, //
        0,
        0,
        0,
        1,
        0, //
    };
}

ColorMatrix combine(const ColorMatrix &first, const ColorMatrix &second)
{
    ColorMatrix result {};
    for (std::size_t row = 0; row < rows; ++row) {
        for (std::size_t column = 0; column < columns; ++column) {
            double sum = column == columns - 1 ? second.at(row * columns + column) : 0.0;
            for (std::size_t k = 0; k < rows; ++k) {
                sum += second.at(row * columns + k) * first.at(k * columns + column);
            }
            result.at(row * columns + column) = sum;
        }
    }
    return result;
}

ColorMatrix adjustmentMatrix(const Adjustment &adjustment)
{
    ColorMatrix matrix = hueMatrix(adjustment.hue);
    matrix = combine(matrix, saturationMatrix(adjustment.saturation));
    matrix = combine(matrix, contrastMatrix(adjustment.contrast));
    return combine(matrix, brightnessMatrix(adjustment.brightness));
}

Rgba applyColorMatrix(const ColorMatrix &matrix, Rgba color)
{
    const std::array<double, rows> in {static_cast<double>(color.r), static_cast<double>(color.g),
        static_cast<double>(color.b), static_cast<double>(color.a)};
    std::array<std::uint8_t, rows> out {};
    for (std::size_t row = 0; row < rows; ++row) {
        double sum = matrix.at(row * columns + columns - 1);
        for (std::size_t k = 0; k < rows; ++k) {
            sum += matrix.at(row * columns + k) * in.at(k);
        }
        out.at(row) = toChannel(sum);
    }
    return {.r = out[0], .g = out[1], .b = out[2], .a = out[3]};
}

void adjustColors(RgbaImage &tile, const PixelRect &area, const ColorMatrix &matrix)
{
    for (int y = area.top; y < area.bottom; ++y) {
        for (int x = area.left; x < area.right; ++x) {
            const Rgba before = tile.pixel(x, y);
            if (before.a != 0) {
                tile.setPixel(x, y, applyColorMatrix(matrix, before));
            }
        }
    }
}

} // namespace click::domain
