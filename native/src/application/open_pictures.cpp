#include "application/open_pictures.h"

#include <utility>

namespace click::application {

OpenPicture::OpenPicture(domain::Document picture, PictureSource from,
    std::optional<std::filesystem::path> file, bool placeholder)
    : history(std::move(picture))
    , source(std::move(from))
    , origin(std::move(file))
    , m_placeholder(placeholder)
{
}

bool OpenPicture::isUntouched() const noexcept
{
    return m_placeholder && source.name.empty() && !history.isDirty() && !history.canUndo()
        && !history.canRedo();
}

OpenPictures::OpenPictures(BlankPicture blank)
    : m_blank(std::move(blank))
{
    m_pictures.push_back(
        std::make_unique<OpenPicture>(m_blank(), PictureSource {}, std::nullopt, true));
}

std::optional<std::size_t> OpenPictures::indexOf(const OpenPicture &picture) const noexcept
{
    for (std::size_t index = 0; index < m_pictures.size(); ++index) {
        if (m_pictures[index].get() == &picture) {
            return index;
        }
    }
    return std::nullopt;
}

OpenPicture &OpenPictures::add(domain::Document picture)
{
    return push(
        std::make_unique<OpenPicture>(std::move(picture), PictureSource {}, std::nullopt, false));
}

std::unique_ptr<OpenPicture> OpenPictures::open(
    domain::Document picture, PictureSource source, std::optional<std::filesystem::path> origin)
{
    auto opened = std::make_unique<OpenPicture>(
        std::move(picture), std::move(source), std::move(origin), false);
    // as camadas novas seguem a numeração das que o arquivo trouxe, como no 1.x
    opened->layersAdded = static_cast<int>(opened->history.picture().layers().size());
    if (active().isUntouched()) {
        return std::exchange(m_pictures[m_active], std::move(opened));
    }
    push(std::move(opened));
    return nullptr;
}

bool OpenPictures::showFile(const std::filesystem::path &path)
{
    for (std::size_t index = 0; index < m_pictures.size(); ++index) {
        if (m_pictures[index]->origin == path) {
            m_active = index;
            return true;
        }
    }
    return false;
}

void OpenPictures::activate(std::size_t index)
{
    if (index < m_pictures.size()) {
        m_active = index;
    }
}

void OpenPictures::next()
{
    m_active = (m_active + 1) % m_pictures.size();
}

void OpenPictures::previous()
{
    m_active = (m_active + m_pictures.size() - 1) % m_pictures.size();
}

std::unique_ptr<OpenPicture> OpenPictures::close(std::size_t index)
{
    if (index >= m_pictures.size()) {
        return nullptr;
    }
    std::unique_ptr<OpenPicture> closed = std::move(m_pictures[index]);
    m_pictures.erase(m_pictures.begin() + static_cast<std::ptrdiff_t>(index));
    if (m_pictures.empty()) {
        m_pictures.push_back(
            std::make_unique<OpenPicture>(m_blank(), PictureSource {}, std::nullopt, true));
    }
    if (index < m_active) {
        --m_active;
    } else if (m_active >= m_pictures.size()) {
        m_active = m_pictures.size() - 1;
    }
    return closed;
}

OpenPicture &OpenPictures::push(std::unique_ptr<OpenPicture> picture)
{
    m_pictures.push_back(std::move(picture));
    m_active = m_pictures.size() - 1;
    return active();
}

} // namespace click::application
