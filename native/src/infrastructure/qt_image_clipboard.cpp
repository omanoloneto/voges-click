#include "infrastructure/qt_image_clipboard.h"

#include "domain/picture_limits.h"
#include "infrastructure/qimage_pixels.h"

#include <QByteArray>
#include <QClipboard>
#include <QGuiApplication>
#include <QImage>
#include <QMimeData>
#include <QString>

#include <cstring>
#include <memory>

using namespace Qt::StringLiterals;

namespace click::infrastructure {

namespace {

const QString markType = u"application/x-voges-click-copy"_s;

} // namespace

void QtImageClipboard::write(const domain::RgbaImage &pixels, std::uint64_t mark)
{
    QImage image(pixels.width(), pixels.height(), QImage::Format_RGBA8888);
    const auto bytes = pixels.bytes();
    const auto rowBytes = static_cast<std::size_t>(pixels.width()) * domain::bytesPerPixel;
    for (int y = 0; y < pixels.height(); ++y) {
        std::memcpy(image.scanLine(y),
            bytes.subspan(static_cast<std::size_t>(y) * rowBytes, rowBytes).data(), rowBytes);
    }
    auto data = std::make_unique<QMimeData>();
    data->setImageData(image);
    data->setData(markType, QByteArray::number(static_cast<qulonglong>(mark)));
    QGuiApplication::clipboard()->setMimeData(data.release());
}

std::expected<application::ClipboardImage, application::PasteFailure> QtImageClipboard::read() const
{
    using application::PasteFailure;
    const QMimeData *data = QGuiApplication::clipboard()->mimeData();
    if (data == nullptr || !data->hasImage()) {
        return std::unexpected(PasteFailure::Empty);
    }
    const auto image = qvariant_cast<QImage>(data->imageData());
    if (image.isNull()) {
        return std::unexpected(PasteFailure::Empty);
    }
    if (!domain::isValidPictureSize(image.width(), image.height())) {
        return std::unexpected(PasteFailure::TooLarge);
    }
    application::ClipboardImage pasted {.pixels = rgbaOf(image), .mark = std::nullopt};
    if (data->hasFormat(markType)) {
        bool parsed = false;
        const qulonglong mark = data->data(markType).toULongLong(&parsed);
        if (parsed) {
            pasted.mark = mark;
        }
    }
    return pasted;
}

} // namespace click::infrastructure
