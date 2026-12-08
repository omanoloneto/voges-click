#pragma once

#include "domain/document.h"

#include <cstdint>

namespace click::application {

// Por que um arquivo não abriu.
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
