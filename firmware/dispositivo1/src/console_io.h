// Consola de desarrollo sobre el monitor serie: hace de unidad. Arma los comandos de la
// especificacion y se los entrega al collar por la radio de consola.
#pragma once

#include <stdint.h>

#include "collar.h"
#include "radio_console.h"

void console_begin(RadioConsole* radio, const ob::Collar* collar);

// Llamar en cada vuelta del loop: lee el monitor serie y ejecuta las lineas completas.
void console_poll(uint32_t now_ms);
