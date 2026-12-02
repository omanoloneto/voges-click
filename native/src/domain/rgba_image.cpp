#include "domain/rgba_image.h"

#include "domain/numeric.h"
#include "domain/picture_limits.h"

#include <cassert>

namespace click::domain {

RgbaImage::RgbaImage(int width, int height)
    : m_width(width)
    , m_height(height)
{
    assert(isValidPictureSize(width, height));
    m_bytes.resize(static_cast<std::size_t>(pictureBytes(width, height)));
}

bool RgbaImage::contains(int x, int y) const noexcept
{
    return x >= 0 && y >= 0 && x < m_width && y < m_height;
}

Rgba RgbaImage::pixel(int x, int y) const noexcept
{
    const std::size_t at = offsetOf(x, y);
    return {.r = m_bytes[at], .g = m_bytes[at + 1], .b = m_bytes[at + 2], .a = m_bytes[at + 3]};
}

void RgbaImage::setPixel(int x, int y, Rgba color) noexcept
{
    const std::size_t at = offsetOf(x, y);
    m_bytes[at] = color.r;
    m_bytes[at + 1] = color.g;
    m_bytes[at + 2] = color.b;
    m_bytes[at + 3] = color.a;
}

void RgbaImage::fill(Rgba color) noexcept
{
    for (std::size_t at = 0; at < m_bytes.size(); at += bytesPerPixel) {
        m_bytes[at] = color.r;
        m_bytes[at + 1] = color.g;
        m_bytes[at + 2] = color.b;
        m_bytes[at + 3] = color.a;
    }
}

bool RgbaImage::hasTransparency() const noexcept
{
    for (std::size_t at = 3; at < m_bytes.size(); at += bytesPerPixel) {
        if (m_bytes[at] != 255) {
            return true;
        }
    }
    return false;
}

std::size_t RgbaImage::offsetOf(int x, int y) const noexcept
{
    assert(contains(x, y));
    return (toSize(y) * toSize(m_width) + toSize(x)) * bytesPerPixel;
}

} // namespace click::domain
