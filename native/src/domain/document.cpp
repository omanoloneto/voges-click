#include "domain/document.h"

#include "domain/picture_limits.h"

#include <algorithm>
#include <cassert>
#include <utility>

namespace click::domain {

namespace {

[[maybe_unused]] bool idsAreUnique(const std::vector<Layer> &layers)
{
    for (auto first = layers.begin(); first != layers.end(); ++first) {
        const bool repeated = std::any_of(std::next(first), layers.end(),
            [&](const Layer &other) { return other.id == first->id; });
        if (repeated) {
            return false;
        }
    }
    return true;
}

} // namespace

Document::Document(int width, int height, std::vector<Layer> layers)
    : m_width(width)
    , m_height(height)
    , m_layers(std::move(layers))
{
    assert(isValidPictureSize(width, height));
    assert(!m_layers.empty());
    assert(idsAreUnique(m_layers));
}

bool Document::isLayered() const noexcept
{
    const Layer &only = m_layers.front();
    return m_layers.size() != 1 || only.opacity != 1 || only.blend != BlendMode::Normal
        || !only.visible;
}

Document Document::withLayers(std::vector<Layer> layers) const
{
    return {m_width, m_height, std::move(layers)};
}

Document Document::replacing(const Layer &layer) const
{
    std::vector<Layer> layers = m_layers;
    for (Layer &other : layers) {
        if (other.id == layer.id) {
            other = layer;
        }
    }
    return withLayers(std::move(layers));
}

} // namespace click::domain
