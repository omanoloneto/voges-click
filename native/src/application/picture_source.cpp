#include "application/picture_source.h"

namespace click::application {

namespace {

std::string fileNameOf(const std::filesystem::path &path)
{
    const std::u8string name = path.filename().u8string();
    return {name.begin(), name.end()};
}

} // namespace

PictureSource openedFrom(const std::filesystem::path &path, ReadLoss loss)
{
    std::string name = fileNameOf(path);
    if (loss != ReadLoss::None) {
        return {.name = std::move(name), .path = std::nullopt, .format = SaveFormat::Psd};
    }
    const std::optional<SaveFormat> format = saveFormatOf(name);
    if (!format.has_value()) {
        // um GIF ou WebP vira um arquivo novo, nunca o original
        return {.name = std::move(name), .path = std::nullopt, .format = SaveFormat::Png};
    }
    return {.name = std::move(name), .path = path, .format = *format};
}

std::optional<std::filesystem::path> savePathOf(
    const PictureSource &source, const domain::Document &picture)
{
    if (!keepsEverything(source.format, picture)) {
        return std::nullopt;
    }
    return source.path;
}

SaveFormat saveAsFormatOf(const PictureSource &source, const domain::Document &picture) noexcept
{
    return keepsEverything(source.format, picture) ? source.format : SaveFormat::Psd;
}

std::string suggestedFileName(
    const PictureSource &source, SaveFormat format, std::string_view untitled)
{
    std::string base = source.name.empty() ? std::string(untitled) : source.name;
    const auto dot = base.rfind('.');
    if (dot != std::string::npos && dot > 0) {
        base.resize(dot);
    }
    return base + '.' + std::string(extensionOf(format));
}

SaveLocation locate(const std::filesystem::path &chosen, SaveFormat chosenFormat)
{
    if (const auto typed = saveFormatOf(fileNameOf(chosen)); typed.has_value()) {
        return {.path = chosen, .format = *typed};
    }
    std::filesystem::path path = chosen;
    path += '.';
    path += std::string(extensionOf(chosenFormat));
    return {.path = std::move(path), .format = chosenFormat};
}

bool keepsEverything(SaveFormat format, const domain::Document &picture) noexcept
{
    return keepsLayers(format) || !picture.isLayered();
}

} // namespace click::application
