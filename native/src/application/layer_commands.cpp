#include "application/layer_commands.h"

#include "domain/layer_merge.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <utility>
#include <vector>

namespace click::application {

namespace {

using domain::Layer;

const Layer *layerWithId(const domain::Document &picture, int id)
{
    const auto &layers = picture.layers();
    const auto found = std::ranges::find(layers, id, &Layer::id);
    return found == layers.end() ? nullptr : &*found;
}

void insertAbove(PictureHistory &history, Layer layer)
{
    std::vector<Layer> layers = history.picture().layers();
    const int id = layer.id;
    layers.insert(layers.begin() + static_cast<std::ptrdiff_t>(history.activeLayerIndex()) + 1,
        std::move(layer));
    history.commit(history.picture().withLayers(std::move(layers)), std::nullopt, id);
}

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

} // namespace

bool addLayer(PictureHistory &history, std::string_view name)
{
    // o traço faz a camada crescer até onde pinta
    insertAbove(history,
        {.id = history.newLayerId(),
            .name = std::string(name),
            .pixels = domain::TiledImage::transparent(1, 1)});
    return true;
}

bool duplicateLayer(PictureHistory &history)
{
    Layer copy = history.activeLayer();
    copy.id = history.newLayerId();
    insertAbove(history, std::move(copy));
    return true;
}

bool deleteLayer(PictureHistory &history)
{
    std::vector<Layer> layers = history.picture().layers();
    if (layers.size() < 2) {
        return false;
    }
    const std::size_t index = history.activeLayerIndex();
    layers.erase(layers.begin() + static_cast<std::ptrdiff_t>(index));
    const int below = layers[index == 0 ? 0 : index - 1].id;
    history.commit(history.picture().withLayers(std::move(layers)), std::nullopt, below);
    return true;
}

bool mergeDown(PictureHistory &history)
{
    const std::size_t index = history.activeLayerIndex();
    if (index == 0) {
        return false;
    }
    std::vector<Layer> layers = history.picture().layers();
    Layer merged = domain::mergedDown(history.picture(), layers[index - 1], layers[index]);
    const int id = merged.id;
    layers[index - 1] = std::move(merged);
    layers.erase(layers.begin() + static_cast<std::ptrdiff_t>(index));
    history.commit(history.picture().withLayers(std::move(layers)), std::nullopt, id);
    return true;
}

bool flatten(PictureHistory &history)
{
    if (!history.picture().isLayered()) {
        return false;
    }
    domain::Document flat = domain::flattenedDocument(history.picture());
    const int id = flat.layers().front().id;
    history.commit(std::move(flat), std::nullopt, id);
    return true;
}

bool moveLayer(PictureHistory &history, std::size_t from, std::size_t to)
{
    std::vector<Layer> layers = history.picture().layers();
    if (from == to || from >= layers.size() || to >= layers.size()) {
        return false;
    }
    Layer moving = std::move(layers[from]);
    layers.erase(layers.begin() + static_cast<std::ptrdiff_t>(from));
    layers.insert(layers.begin() + static_cast<std::ptrdiff_t>(to), std::move(moving));
    history.commit(history.picture().withLayers(std::move(layers)));
    return true;
}

bool moveActiveLayer(PictureHistory &history, int step)
{
    const auto index = static_cast<std::ptrdiff_t>(history.activeLayerIndex());
    const auto last = static_cast<std::ptrdiff_t>(history.picture().layers().size()) - 1;
    const std::ptrdiff_t to = std::clamp<std::ptrdiff_t>(index + step, 0, last);
    return moveLayer(history, static_cast<std::size_t>(index), static_cast<std::size_t>(to));
}

bool moveActiveLayerToTop(PictureHistory &history)
{
    return moveLayer(history, history.activeLayerIndex(), history.picture().layers().size() - 1);
}

bool moveActiveLayerToBottom(PictureHistory &history)
{
    return moveLayer(history, history.activeLayerIndex(), 0);
}

bool activateLayerBy(PictureHistory &history, int step)
{
    const auto index = static_cast<std::ptrdiff_t>(history.activeLayerIndex()) + step;
    const auto &layers = history.picture().layers();
    if (step == 0 || index < 0 || std::cmp_greater_equal(index, layers.size())) {
        return false;
    }
    history.setActiveLayer(layers[static_cast<std::size_t>(index)].id);
    return true;
}

bool renameLayer(PictureHistory &history, int id, std::string_view name)
{
    const Layer *layer = layerWithId(history.picture(), id);
    const std::string_view clean = trimmed(name);
    if (layer == nullptr || clean.empty() || clean == layer->name) {
        return false;
    }
    Layer renamed = *layer;
    renamed.name = std::string(clean);
    history.commit(history.picture().replacing(renamed));
    return true;
}

bool setLayerVisible(PictureHistory &history, int id, bool visible)
{
    const Layer *layer = layerWithId(history.picture(), id);
    if (layer == nullptr || layer->visible == visible) {
        return false;
    }
    Layer changed = *layer;
    changed.visible = visible;
    history.commit(history.picture().replacing(changed));
    return true;
}

bool toggleActiveLayerVisible(PictureHistory &history)
{
    const Layer &layer = history.activeLayer();
    return setLayerVisible(history, layer.id, !layer.visible);
}

bool setActiveLayerOpacity(PictureHistory &history, double opacity)
{
    Layer layer = history.activeLayer();
    const double value = std::clamp(opacity, 0.0, 1.0);
    if (value == layer.opacity) {
        return false;
    }
    layer.opacity = value;
    history.commit(history.picture().replacing(layer), "opacity " + std::to_string(layer.id));
    return true;
}

bool setActiveLayerBlend(PictureHistory &history, domain::BlendMode blend)
{
    Layer layer = history.activeLayer();
    if (layer.blend == blend) {
        return false;
    }
    layer.blend = blend;
    history.commit(history.picture().replacing(layer));
    return true;
}

domain::Document withActiveLayerMoved(const PictureHistory &history, int dx, int dy)
{
    Layer layer = history.activeLayer();
    layer.offsetX += dx;
    layer.offsetY += dy;
    return history.picture().replacing(layer);
}

bool moveActiveLayerBy(PictureHistory &history, int dx, int dy)
{
    if (dx == 0 && dy == 0) {
        return false;
    }
    history.commit(withActiveLayerMoved(history, dx, dy));
    return true;
}

} // namespace click::application
