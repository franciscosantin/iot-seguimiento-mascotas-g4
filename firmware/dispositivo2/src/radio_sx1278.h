// Acceso real al modulo SX1278 (Ra-01) con RadioLib. Implementa ILoRaChip: toda la
// logica (half-duplex, cola, timeouts) esta en lib/radio/radio_lora.cpp y se prueba
// en la PC; esto es solo la capa fina con la libreria y NO SE PROBO con hardware.
#pragma once

#include "lora_chip.h"

namespace ob {

// Devuelve siempre el mismo chip. Los pines salen de config.h.
ILoRaChip* hw_lora_chip();

}  // namespace ob
