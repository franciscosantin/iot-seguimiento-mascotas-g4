// CRC-16/CCITT-FALSE: polinomio 0x1021, init 0xFFFF, sin reflexion ni XOR final.
// Logica pura: no depende de Arduino ni del hardware.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ob {

// Vector de prueba: crc16_ccitt_false("123456789", 9) == 0x29B1
uint16_t crc16_ccitt_false(const uint8_t* data, size_t len);

}  // namespace ob
