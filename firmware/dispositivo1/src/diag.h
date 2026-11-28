// Registros de diagnostico por el monitor serie. Nunca muestran coordenadas en claro:
// informan secuencia, estado del fix, antiguedad, bateria y contadores.
#pragma once

#include <Arduino.h>

#include "collar.h"

void diag_banner();

// Una linea con el estado del collar y sus contadores.
void diag_status(const ob::Collar& collar, uint32_t now_ms);

// Una trama en hexadecimal, y debajo que es y que lleva.
void diag_frame(const __FlashStringHelper* tag, const uint8_t* frame, size_t len);
