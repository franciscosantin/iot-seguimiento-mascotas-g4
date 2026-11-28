// Watchdog de mentira: solo registra que se activo y cuantas veces se alimento.
#pragma once

#include <Arduino.h>

#define WDTO_8S 9

inline void wdt_enable(int) { stub::wdt_enabled = true; }
inline void wdt_reset() { ++stub::wdt_resets; }
