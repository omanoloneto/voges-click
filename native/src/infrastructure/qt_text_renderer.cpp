#include "infrastructure/qt_text_renderer.h"

#include "domain/opaque_bounds.h"
#include "domain/picture_limits.h"
#include "infrastructure/qimage_pixels.h"

#include <QColor>
#include <QFont>
#include <QFontMetricsF>
#include <QImage>
#include <QPainter>
#include <QString>

#include <algorithm>
#include <cmath>

namespace click::infrastructure {

std::optional<domain::RgbaImage> QtTextRenderer::render(
    std::string_view text, const application::TextStyle &style) const
{
    const QString words = QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
    QFont font;
    font.setPixelSize(std::max(1, static_cast<int>(std::lround(style.size))));
    font.setBold(style.bold);
    const QFontMetricsF metrics(font);
    // as linhas não quebram sozinhas: cada "\n" é uma linha
    const QRectF box =
        metrics.boundingRect(QRectF(0, 0, domain::maxPictureSide, domain::maxPictureSide),
            Qt::AlignLeft | Qt::AlignTop, words);
    const int width =
        std::clamp(static_cast<int>(std::ceil(box.right())), 1, domain::maxPictureSide);
    const int height =
        std::clamp(static_cast<int>(std::ceil(box.bottom())), 1, domain::maxPictureSide);
    QImage image(width, height, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::TextAntialiasing);
    painter.setFont(font);
    painter.setPen(QColor(style.color.r, style.color.g, style.color.b, style.color.a));
    painter.drawText(QRectF(0, 0, width, height), Qt::AlignLeft | Qt::AlignTop, words);
    painter.end();
    domain::RgbaImage pixels = rgbaOf(image);
    // só espaços, ou uma fonte sem essas letras
    if (!domain::opaqueBounds(pixels).has_value()) {
        return std::nullopt;
    }
    return pixels;
}

} // namespace click::infrastructure
