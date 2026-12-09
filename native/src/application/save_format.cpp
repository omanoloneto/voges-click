#include "application/save_format.h"

#include <algorithm>
#include <cctype>

namespace click::application {

namespace {

bool sameLetters(std::string_view a, std::string_view b) noexcept
{
    return std::ranges::equal(a, b, [](char left, char right) {
        return std::tolower(static_cast<unsigned char>(left))
            == std::tolower(static_cast<unsigned char>(right));
    });
}

} // namespace

std::string_view extensionOf(SaveFormat format) noexcept
{
    switch (format) {
    case SaveFormat::Psd:
        return "psd";
    case SaveFormat::Png:
        return "png";
    case SaveFormat::Jpeg:
        return "jpg";
    case SaveFormat::Bmp:
        return "bmp";
    }
    return "png";
}

bool keepsTransparency(SaveFormat format) noexcept
{
    return format == SaveFormat::Psd || format == SaveFormat::Png;
}

bool keepsLayers(SaveFormat format) noexcept
{
    return format == SaveFormat::Psd;
}

std::optional<SaveFormat> saveFormatOf(std::string_view fileName)
{
    const auto dot = fileName.rfind('.');
    if (dot == std::string_view::npos) {
        return std::nullopt;
    }
    const std::string_view extension = fileName.substr(dot + 1);
    if (sameLetters(extension, "jpeg")) {
        return SaveFormat::Jpeg;
    }
    for (const SaveFormat format : saveFormats) {
        if (sameLetters(extension, extensionOf(format))) {
            return format;
        }
    }
    return std::nullopt;
}

} // namespace click::application
