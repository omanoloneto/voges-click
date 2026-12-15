#pragma once

#include "application/picture_history.h"
#include "application/workers.h"
#include "domain/resampling.h"

namespace click::application {

// A figura com outro tamanho. stretch estica todas as camadas junto; sem ele só a folha cresce ou
// diminui a partir do canto de cima à esquerda, e o desenho fica do mesmo tamanho, como no 1.x.
bool resizePicture(PictureHistory &history, Workers &workers, int width, int height, bool stretch);

// A figura inteira girada um quarto de volta ou espelhada, com todas as camadas.
bool turnPicture(PictureHistory &history, Workers &workers, domain::Turn turn);

} // namespace click::application
