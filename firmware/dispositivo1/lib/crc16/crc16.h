// CRC-16/CCITT-FALSE: polinomio 0x1021, valor inicial 0xFFFF, sin reflexion ni XOR final.
// Vector de prueba: "123456789" -> 0x29B1.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ob {

uint16_t crc16_ccitt_false(const uint8_t* data, size_t len);

}  // namespace ob
