#include "domain/blending.h"

#include "domain/picture_limits.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <utility>

namespace click::domain {

namespace {

using Bytes = std::span<std::uint8_t>;
using ConstBytes = std::span<const std::uint8_t>;
using Row = void (*)(double opacity, ConstBytes source, Bytes backdrop);

// Canais de 0 a 1, sem o alfa.
struct Color {
    double r = 0;
    double g = 0;
    double b = 0;
};

constexpr std::size_t alphaAt = 3;

std::uint8_t toByte(double value)
{
    return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0, 1.0) * 255));
}

Color colorAt(ConstBytes bytes, std::size_t at)
{
    return {.r = bytes[at] / 255.0, .g = bytes[at + 1] / 255.0, .b = bytes[at + 2] / 255.0};
}

double darken(double backdrop, double source)
{
    return std::min(backdrop, source);
}

double lighten(double backdrop, double source)
{
    return std::max(backdrop, source);
}

double multiply(double backdrop, double source)
{
    return backdrop * source;
}

double screen(double backdrop, double source)
{
    return backdrop + source - backdrop * source;
}

double colorBurn(double backdrop, double source)
{
    if (backdrop >= 1) {
        return 1;
    }
    if (source <= 0) {
        return 0;
    }
    return 1 - std::min(1.0, (1 - backdrop) / source);
}

double colorDodge(double backdrop, double source)
{
    if (backdrop <= 0) {
        return 0;
    }
    if (source >= 1) {
        return 1;
    }
    return std::min(1.0, backdrop / (1 - source));
}

double hardLight(double backdrop, double source)
{
    return source <= 0.5 ? multiply(backdrop, 2 * source) : screen(backdrop, 2 * source - 1);
}

double overlay(double backdrop, double source)
{
    // é o hard light com os dois trocados
    // NOLINTNEXTLINE(readability-suspicious-call-argument)
    return hardLight(source, backdrop);
}

double softLight(double backdrop, double source)
{
    if (source <= 0.5) {
        return backdrop - (1 - 2 * source) * backdrop * (1 - backdrop);
    }
    const double lifted =
        backdrop <= 0.25 ? ((16 * backdrop - 12) * backdrop + 4) * backdrop : std::sqrt(backdrop);
    return backdrop + (2 * source - 1) * (lifted - backdrop);
}

double difference(double backdrop, double source)
{
    return std::abs(backdrop - source);
}

double exclusion(double backdrop, double source)
{
    return backdrop + source - 2 * backdrop * source;
}

double luminosityOf(Color color)
{
    return 0.3 * color.r + 0.59 * color.g + 0.11 * color.b;
}

double saturationOf(Color color)
{
    return std::max({color.r, color.g, color.b}) - std::min({color.r, color.g, color.b});
}

// A cor com a luminosidade pedida; o que passar de 0 ou de 1 volta para
// dentro sem mudar a luminosidade.
Color withLuminosity(Color color, double luminosity)
{
    const double shift = luminosity - luminosityOf(color);
    Color moved {.r = color.r + shift, .g = color.g + shift, .b = color.b + shift};
    const double low = std::min({moved.r, moved.g, moved.b});
    const double high = std::max({moved.r, moved.g, moved.b});
    const auto pulled = [luminosity, low, high](double channel) {
        if (low < 0) {
            channel = luminosity + (channel - luminosity) * luminosity / (luminosity - low);
        }
        if (high > 1) {
            channel = luminosity + (channel - luminosity) * (1 - luminosity) / (high - luminosity);
        }
        return channel;
    };
    return {.r = pulled(moved.r), .g = pulled(moved.g), .b = pulled(moved.b)};
}

Color withSaturation(Color color, double saturation)
{
    const double low = std::min({color.r, color.g, color.b});
    const double high = std::max({color.r, color.g, color.b});
    if (high <= low) {
        return {};
    }
    const double scale = saturation / (high - low);
    return {
        .r = (color.r - low) * scale, .g = (color.g - low) * scale, .b = (color.b - low) * scale};
}

Color hue(Color backdrop, Color source)
{
    return withLuminosity(withSaturation(source, saturationOf(backdrop)), luminosityOf(backdrop));
}

Color saturation(Color backdrop, Color source)
{
    return withLuminosity(withSaturation(backdrop, saturationOf(source)), luminosityOf(backdrop));
}

Color color(Color backdrop, Color source)
{
    return withLuminosity(source, luminosityOf(backdrop));
}

Color luminosity(Color backdrop, Color source)
{
    return withLuminosity(backdrop, luminosityOf(source));
}

template <double (*channel)(double, double)>
Color eachChannel(Color backdrop, Color source)
{
    return {.r = channel(backdrop.r, source.r),
        .g = channel(backdrop.g, source.g),
        .b = channel(backdrop.b, source.b)};
}

// Onde só um dos dois pinta, fica a cor dele; onde os dois pintam, a mistura.
template <Color (*mix)(Color, Color)>
void mixedRow(double opacity, ConstBytes source, Bytes backdrop)
{
    for (std::size_t at = 0; at < source.size(); at += bytesPerPixel) {
        const double sourceAlpha = source[at + alphaAt] / 255.0 * opacity;
        if (sourceAlpha <= 0) {
            continue;
        }
        const double backdropAlpha = backdrop[at + alphaAt] / 255.0;
        const double alpha = sourceAlpha + backdropAlpha - sourceAlpha * backdropAlpha;
        const Color over = colorAt(source, at);
        const Color under = colorAt(backdrop, at);
        const Color mixed = backdropAlpha > 0 ? mix(under, over) : over;
        const double onlySource = sourceAlpha * (1 - backdropAlpha) / alpha;
        const double onlyBackdrop = backdropAlpha * (1 - sourceAlpha) / alpha;
        const double both = sourceAlpha * backdropAlpha / alpha;
        backdrop[at] = toByte(onlySource * over.r + onlyBackdrop * under.r + both * mixed.r);
        backdrop[at + 1] = toByte(onlySource * over.g + onlyBackdrop * under.g + both * mixed.g);
        backdrop[at + 2] = toByte(onlySource * over.b + onlyBackdrop * under.b + both * mixed.b);
        backdrop[at + alphaAt] = toByte(alpha);
    }
}

// Soma as duas tintas, cor e alfa, e para no máximo.
void linearDodgeRow(double opacity, ConstBytes source, Bytes backdrop)
{
    for (std::size_t at = 0; at < source.size(); at += bytesPerPixel) {
        const double sourceAlpha = source[at + alphaAt] / 255.0 * opacity;
        if (sourceAlpha <= 0) {
            continue;
        }
        const double backdropAlpha = backdrop[at + alphaAt] / 255.0;
        const double alpha = std::min(1.0, sourceAlpha + backdropAlpha);
        const Color over = colorAt(source, at);
        const Color under = colorAt(backdrop, at);
        const auto added = [sourceAlpha, backdropAlpha, alpha](double above, double below) {
            return toByte(std::min(1.0, above * sourceAlpha + below * backdropAlpha) / alpha);
        };
        backdrop[at] = added(over.r, under.r);
        backdrop[at + 1] = added(over.g, under.g);
        backdrop[at + 2] = added(over.b, under.b);
        backdrop[at + alphaAt] = toByte(alpha);
    }
}

constexpr std::uint32_t opaque = 255;

constexpr std::uint8_t rounded(std::uint32_t value, std::uint32_t divisor)
{
    return static_cast<std::uint8_t>((value + divisor / 2) / divisor);
}

// O modo de quase toda camada: em inteiros, e sem divisão onde o fundo já é opaco.
void normalRow(double opacity, ConstBytes source, Bytes backdrop)
{
    const auto scale =
        static_cast<std::uint32_t>(std::lround(std::clamp(opacity, 0.0, 1.0) * 65536));
    for (std::size_t at = 0; at < source.size(); at += bytesPerPixel) {
        const std::uint32_t alpha = (source[at + alphaAt] * scale + 32768) >> 16U;
        if (alpha == 0) {
            continue;
        }
        const std::uint32_t under = backdrop[at + alphaAt];
        if (alpha == opaque || under == 0) {
            backdrop[at] = source[at];
            backdrop[at + 1] = source[at + 1];
            backdrop[at + 2] = source[at + 2];
            backdrop[at + alphaAt] = static_cast<std::uint8_t>(alpha);
            continue;
        }
        const std::uint32_t sourceWeight = alpha * opaque;
        const std::uint32_t backdropWeight = under * (opaque - alpha);
        const std::uint32_t total = sourceWeight + backdropWeight;
        for (std::size_t channel = at; channel < at + alphaAt; ++channel) {
            backdrop[channel] =
                rounded(source[channel] * sourceWeight + backdrop[channel] * backdropWeight, total);
        }
        backdrop[at + alphaAt] = rounded(total, opaque);
    }
}

// Na ordem de BlendMode.
constexpr std::array<Row, blendModes.size()> rows {
    normalRow,
    mixedRow<eachChannel<darken>>,
    mixedRow<eachChannel<multiply>>,
    mixedRow<eachChannel<colorBurn>>,
    mixedRow<eachChannel<lighten>>,
    mixedRow<eachChannel<screen>>,
    mixedRow<eachChannel<colorDodge>>,
    linearDodgeRow,
    mixedRow<eachChannel<overlay>>,
    mixedRow<eachChannel<softLight>>,
    mixedRow<eachChannel<hardLight>>,
    mixedRow<eachChannel<difference>>,
    mixedRow<eachChannel<exclusion>>,
    mixedRow<hue>,
    mixedRow<saturation>,
    mixedRow<color>,
    mixedRow<luminosity>,
};

} // namespace

void blendRow(BlendMode mode, double opacity, ConstBytes source, Bytes backdrop)
{
    assert(source.size() == backdrop.size() && source.size() % bytesPerPixel == 0);
    if (opacity <= 0) {
        return;
    }
    rows.at(std::to_underlying(mode))(std::min(opacity, 1.0), source, backdrop);
}

} // namespace click::domain
