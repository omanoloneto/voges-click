#include "application/text_layer.h"

#include <cctype>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

namespace click::application {

namespace {

std::string_view trimmed(std::string_view text)
{
    const auto isSpace = [](char letter) {
        return std::isspace(static_cast<unsigned char>(letter)) != 0;
    };
    while (!text.empty() && isSpace(text.front())) {
        text.remove_prefix(1);
    }
    while (!text.empty() && isSpace(text.back())) {
        text.remove_suffix(1);
    }
    return text;
}

// O começo de uma letra em UTF-8: todo byte que não é de continuação.
bool startsALetter(char byte)
{
    return (static_cast<unsigned char>(byte) & 0xC0U) != 0x80U;
}

} // namespace

std::string textLayerName(std::string_view text)
{
    constexpr int maxLetters = 30;
    const std::string_view clean = trimmed(text);
    const std::string_view line = clean.substr(0, clean.find('\n'));
    int letters = 0;
    for (std::size_t at = 0; at < line.size(); ++at) {
        if (startsALetter(line[at]) && letters++ == maxLetters) {
            return std::string(line.substr(0, at));
        }
    }
    return std::string(line);
}

bool addTextLayer(PictureHistory &history, const TextRenderer &renderer, std::string_view text,
    domain::Point at, const TextStyle &style)
{
    const std::string_view clean = trimmed(text);
    if (clean.empty()) {
        return false;
    }
    std::optional<domain::RgbaImage> image = renderer.render(clean, style);
    if (!image.has_value()) {
        return false;
    }
    domain::Layer layer {.id = history.newLayerId(),
        .name = textLayerName(clean),
        .pixels = domain::TiledImage::fromImage(*image),
        .offsetX = static_cast<int>(std::floor(at.x)),
        .offsetY = static_cast<int>(std::floor(at.y))};
    std::vector<domain::Layer> layers = history.picture().layers();
    const int id = layer.id;
    layers.insert(layers.begin() + static_cast<std::ptrdiff_t>(history.activeLayerIndex()) + 1,
        std::move(layer));
    history.commit(history.picture().withLayers(std::move(layers)), std::nullopt, id);
    return true;
}

} // namespace click::application
