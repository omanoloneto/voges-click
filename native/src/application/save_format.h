#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace click::application {

// Os formatos em que o app salva, na ordem do menu.
enum class SaveFormat : std::uint8_t {
    Psd,
    Png,
    Jpeg,
    Bmp,
};

inline constexpr std::array saveFormats {
    SaveFormat::Psd,
    SaveFormat::Png,
    SaveFormat::Jpeg,
    SaveFormat::Bmp,
};

// Tudo o que o app abre, pela extensão.
inline constexpr std::array<std::string_view, 11> openableExtensions {
    "psd",
    "png",
    "jpg",
    "jpeg",
    "bmp",
    "gif",
    "webp",
    "tif",
    "tiff",
    "ico",
    "tga",
};

// A extensão que um arquivo novo desse formato recebe.
[[nodiscard]] std::string_view extensionOf(SaveFormat format) noexcept;

// JPEG e BMP não guardam transparência: o que é transparente vira branco.
[[nodiscard]] bool keepsTransparency(SaveFormat format) noexcept;

[[nodiscard]] bool keepsLayers(SaveFormat format) noexcept;

// O formato de um nome de arquivo, pela extensão em qualquer caixa; vazio para o que o app não
// salva.
[[nodiscard]] std::optional<SaveFormat> saveFormatOf(std::string_view fileName);

} // namespace click::application
