// GPS simulado: genera las sentencias NMEA (GGA y GSA) de un receptor que recorre una ruta
// pregrabada. El firmware se las pasa a TinyGPS++ igual que si vinieran del modulo real.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ob {

constexpr size_t kNmeaMaxLen = 88;

struct RoutePoint {
  int32_t lat_e6;
  int32_t lon_e6;
};

// Ruta de ejemplo: una vuelta corta que empieza en el punto de los vectores oficiales.
extern const RoutePoint kDefaultRoute[];
extern const uint8_t kDefaultRouteLen;

// Posicion a los `t_s` segundos: avanza de un punto al siguiente en `seconds_per_leg`
// segundos, interpolando, y al terminar vuelve al primero.
RoutePoint route_position(const RoutePoint* route, uint8_t count, uint8_t seconds_per_leg,
                          uint32_t t_s);

// Escriben una sentencia completa, con suma de control y fin de linea, y devuelven su largo
// (0 si no entra en `cap`). Con `has_fix` en false es la de un receptor sin senal.
size_t nmea_gga(const RoutePoint& p, uint32_t t_s, bool has_fix, char* out, size_t cap);
size_t nmea_gsa(bool has_fix, char* out, size_t cap);

}  // namespace ob
