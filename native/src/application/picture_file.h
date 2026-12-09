#pragma once

#include "domain/document.h"

#include <cstdint>

namespace click::application {

// Por que um arquivo não abriu.
// Toda a memória que os pixels de um arquivo podem pedir ao abrir: um PSD de
// 100 MB pode prometer dezenas de GB em camadas comprimidas.
constexpr std::uint64_t readMemoryLimit = std::uint64_t {4} * 1024 * 1024 * 1024;

enum class ReadFailure : std::uint8_t {
    // não é uma figura, ou está estragado
    NotAPicture,
    // uma figura de um tipo que ainda não lemos
    Unsupported,
    // passa do tamanho de figura ou da memória que um arquivo pode pedir
    TooLarge,
};

// Quanto do arquivo chegou à figura.
enum class ReadLoss : std::uint8_t {
    None,
    // as camadas vieram, mas não tudo o que tinham: grupos, máscaras, efeitos, texto editável
    Simplified,
    // só a figura pronta veio, numa camada só
    Flattened,
};

struct ReadPicture {
    domain::Document document;
    ReadLoss loss = ReadLoss::None;
};

} // namespace click::application
