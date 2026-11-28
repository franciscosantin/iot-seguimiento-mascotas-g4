// GPS del collar: las sentencias NMEA, generadas desde la ruta o leidas del modulo real,
// pasan siempre por TinyGPS++. De ahi sale la lectura que usa la logica.
#pragma once

#include <stdint.h>

#include "collar.h"

void gps_begin();

// Llamar en cada vuelta del loop: alimenta a TinyGPS++ con lo que haya disponible.
void gps_poll(uint32_t now_ms);

ob::GpsReading gps_reading();
