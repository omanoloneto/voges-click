#pragma once

#include "domain/document.h"

namespace click::benchmarks {

inline constexpr int largePictureSide = 8192;
inline constexpr int layerCount = 24;

// A figura do benchmark do 1.x (benchmark/large_picture.dart): uma montagem de
// fotos com um fundo opaco, três camadas de um quarto do tamanho e vinte
// pedaços menores; uma em cada cinco a 60 %, uma em cada oito em Multiply.
// Sempre a mesma, em qualquer sistema.
[[nodiscard]] domain::Document largePicture(int side = largePictureSide);

} // namespace click::benchmarks
