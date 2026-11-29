// Registros de diagnostico por el monitor serie. Nunca muestran coordenadas en claro:
// informan secuencia, estado del fix, antiguedad, bateria y contadores.
#pragma once

#include <Arduino.h>

#include "collar.h"

void diag_banner();

// Una linea con el estado del collar y sus contadores.
void diag_status(const ob::Collar& collar, uint32_t now_ms);

// Una linea con el sentido y el contenido de la trama, y debajo sus bytes en hexadecimal.
void diag_sent(const uint8_t* frame, size_t len);
void diag_received(const uint8_t* bytes, size_t len);
