// Acceso al hardware del collar que no es radio ni GPS: buzzer, LED, bateria y watchdog.
#pragma once

#include <stdint.h>

// Deja las salidas apagadas y activa el watchdog. Llamar primero en setup().
void hw_begin();
void hw_watchdog_reset();

// Enciende o apaga juntos el buzzer y el LED. Solo toca los pines cuando el estado cambia.
void hw_set_alert(bool on);

// Bateria en 0..100, o 0xFF si no se mide.
uint8_t hw_battery_pct();

// Llave de la simulacion: true mientras el GPS simulado "tiene senal".
bool hw_gps_signal();

uint16_t hw_random_seed();
