#include "infrastructure/qimage_pixels.h"

#include "domain/numeric.h"
#include "domain/picture_limits.h"

#include <cstring>

namespace click::infrastructure {

domain::RgbaImage rgbaOf(const QImage &image)
{
    const QImage straight = image.convertToFormat(QImage::Format_RGBA8888);
    domain::RgbaImage pixels(straight.width(), straight.height());
    const std::size_t rowBytes = domain::toSize(straight.width()) * domain::bytesPerPixel;
    for (int y = 0; y < straight.height(); ++y) {
        std::memcpy(pixels.bytes().subspan(domain::toSize(y) * rowBytes, rowBytes).data(),
            straight.constScanLine(y), rowBytes);
    }
    return pixels;
}

} // namespace click::infrastructure
