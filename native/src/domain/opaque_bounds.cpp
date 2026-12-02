#include "domain/opaque_bounds.h"

namespace click::domain {

namespace {

bool rowIsEmpty(const RgbaImage &image, int y)
{
    for (int x = 0; x < image.width(); ++x) {
        if (image.pixel(x, y).a != 0) {
            return false;
        }
    }
    return true;
}

} // namespace

std::optional<PixelRect> opaqueBounds(const RgbaImage &image)
{
    int top = 0;
    while (top < image.height() && rowIsEmpty(image, top)) {
        ++top;
    }
    if (top == image.height()) {
        return std::nullopt;
    }
    int bottom = image.height();
    while (rowIsEmpty(image, bottom - 1)) {
        --bottom;
    }

    int left = image.width();
    int right = 0;
    for (int y = top; y < bottom; ++y) {
        for (int x = 0; x < left; ++x) {
            if (image.pixel(x, y).a != 0) {
                left = x;
                break;
            }
        }
        for (int x = image.width() - 1; x >= right; --x) {
            if (image.pixel(x, y).a != 0) {
                right = x + 1;
                break;
            }
        }
    }
    return PixelRect {.left = left, .top = top, .right = right, .bottom = bottom};
}

} // namespace click::domain
