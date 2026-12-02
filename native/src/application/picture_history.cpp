#include "application/picture_history.h"

#include "domain/picture_limits.h"

#include <algorithm>
#include <set>
#include <utility>

namespace click::application {

namespace {

using domain::Document;
using domain::Layer;
using domain::Tile;

int highestLayerId(const Document &picture)
{
    return std::ranges::max(picture.layers(), {}, &Layer::id).id;
}

void collectTiles(const Document &picture, std::set<const Tile *> &tiles)
{
    for (const Layer &layer : picture.layers()) {
        for (const Tile *tile : layer.pixels.tiles()) {
            tiles.insert(tile);
        }
    }
}

} // namespace

PictureHistory::PictureHistory(Document picture, std::int64_t historyBytes)
    : m_historyBytes(historyBytes)
    , m_picture(std::make_shared<const Document>(std::move(picture)))
    , m_saved(m_picture)
    , m_activeId(m_picture->layers().back().id)
    , m_nextId(highestLayerId(*m_picture) + 1)
{
}

std::size_t PictureHistory::activeLayerIndex() const noexcept
{
    const auto &layers = m_picture->layers();
    const auto found = std::ranges::find(layers, m_activeId, &Layer::id);
    return found == layers.end() ? layers.size() - 1
                                 : static_cast<std::size_t>(found - layers.begin());
}

const Layer &PictureHistory::activeLayer() const noexcept
{
    return m_picture->layers()[activeLayerIndex()];
}

void PictureHistory::setActiveLayer(int id)
{
    if (id == m_activeId || !std::ranges::contains(m_picture->layers(), id, &Layer::id)) {
        return;
    }
    m_activeId = id;
    m_mergeKey.reset();
}

void PictureHistory::commit(
    Document next, std::optional<std::string_view> mergeKey, std::optional<int> activeId)
{
    m_redo.clear();
    const bool merges = mergeKey.has_value() && m_mergeKey == mergeKey && !m_undo.empty();
    if (!merges) {
        m_undo.push_back(m_picture);
    }
    m_picture = std::make_shared<const Document>(std::move(next));
    m_mergeKey = mergeKey.transform([](std::string_view key) { return std::string(key); });
    if (activeId.has_value()) {
        m_activeId = *activeId;
    }
    trim();
    changed(true);
}

void PictureHistory::undo()
{
    if (m_undo.empty()) {
        return;
    }
    m_redo.push_back(m_picture);
    m_picture = m_undo.back();
    m_undo.pop_back();
    changed(false);
}

void PictureHistory::redo()
{
    if (m_redo.empty()) {
        return;
    }
    m_undo.push_back(m_picture);
    m_picture = m_redo.back();
    m_redo.pop_back();
    changed(false);
}

void PictureHistory::replace(Document picture)
{
    m_undo.clear();
    m_redo.clear();
    m_picture = std::make_shared<const Document>(std::move(picture));
    m_saved = m_picture;
    m_activeId = m_picture->layers().back().id;
    m_nextId = highestLayerId(*m_picture) + 1;
    changed(false);
}

void PictureHistory::markSaved()
{
    m_saved = m_picture;
    m_mergeKey.reset();
}

std::int64_t PictureHistory::undoBytes() const
{
    std::set<const Tile *> shown;
    collectTiles(*m_picture, shown);
    std::set<const Tile *> held;
    for (const Step &step : m_undo) {
        collectTiles(*step, held);
    }
    const auto extra =
        std::ranges::count_if(held, [&](const Tile *tile) { return !shown.contains(tile); });
    return extra * domain::tileBytes;
}

void PictureHistory::changed(bool keepMerge)
{
    if (!keepMerge) {
        m_mergeKey.reset();
    }
    if (!std::ranges::contains(m_picture->layers(), m_activeId, &Layer::id)) {
        m_activeId = m_picture->layers().back().id;
    }
    ++m_revision;
}

// Os passos mais antigos saem primeiro, mas um sempre fica.
void PictureHistory::trim()
{
    while (m_undo.size() > 1 && undoBytes() > m_historyBytes) {
        m_undo.erase(m_undo.begin());
    }
}

} // namespace click::application
