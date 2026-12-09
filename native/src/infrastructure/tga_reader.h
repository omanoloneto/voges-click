#pragma once

#include "application/picture_file.h"
#include "domain/rgba_image.h"

#include <cstdint>
#include <expected>
#include <span>

namespace click::infrastructure {

// Lê um TGA: cores diretas, paleta ou tons de cinza, com ou sem RLE, de 8 a 32
// bits, com as linhas de cima para baixo ou de baixo para cima. O leitor do Qt
// só abre um desses tipos, e só com o rodapé que muitos programas não gravam.
// O TGA não tem assinatura: NotAPicture quando o cabeçalho não é de um TGA.
// TooLarge quando ler pediria mais que memoryLimit: a imagem e os tiles dela.
[[nodiscard]] std::expected<domain::RgbaImage, application::ReadFailure> readTga(
    std::span<const std::uint8_t> bytes, std::uint64_t memoryLimit = application::readMemoryLimit);

} // namespace click::infrastructure
