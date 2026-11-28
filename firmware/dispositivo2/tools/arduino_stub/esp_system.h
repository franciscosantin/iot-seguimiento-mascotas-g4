// Falso, solo para make check-main (ver Arduino.h).
#pragma once
#include <stdint.h>
inline uint32_t esp_random() { return 0x5A; }
