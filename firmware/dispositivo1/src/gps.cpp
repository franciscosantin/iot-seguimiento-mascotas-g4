#include "gps.h"

#include <Arduino.h>
#include <TinyGPS++.h>

#include "config.h"
#include "hw.h"

#if GPS_SIMULATED
#include "nmea_route.h"
#else
#include <SoftwareSerial.h>
#endif

namespace {

TinyGPSPlus g_gps;
// Campo 2 de GSA: 1 = sin fix, 2 = 2D, 3 = 3D. TinyGPS++ no lo interpreta por su cuenta.
TinyGPSCustom g_fix_mode(g_gps, "GPGSA", 2);
bool g_is_3d = false;

// Grados y milmillonesimas de TinyGPS++ -> grados x 10^6, sin punto flotante.
int32_t to_e6(const RawDegrees& d) {
  const int32_t v = static_cast<int32_t>(d.deg) * 1000000L +
                    static_cast<int32_t>((d.billionths + 500) / 1000);
  return d.negative ? -v : v;
}

#if GPS_SIMULATED

bool g_started = false;
uint32_t g_last_ms = 0;

void feed(const char* sentence, size_t len) {
  for (size_t i = 0; i < len; ++i) g_gps.encode(sentence[i]);
}

#else

SoftwareSerial g_port(GPS_RX_PIN, GPS_TX_PIN);

#endif

}  // namespace

// ---- Origen de las sentencias ----
#if GPS_SIMULATED

void gps_begin() {}

// Una vez por segundo, como el modulo real: una sentencia GGA y una GSA.
void gps_poll(uint32_t now_ms) {
  if (g_started && now_ms - g_last_ms < 1000) return;
  g_started = true;
  g_last_ms = now_ms;

  const uint32_t t_s = now_ms / 1000;
  const bool signal = hw_gps_signal();
  const ob::RoutePoint p =
      ob::route_position(ob::kDefaultRoute, ob::kDefaultRouteLen, GPS_SIM_SECONDS_PER_LEG, t_s);
  char sentence[ob::kNmeaMaxLen];
  feed(sentence, ob::nmea_gga(p, t_s, signal, sentence, sizeof(sentence)));
  feed(sentence, ob::nmea_gsa(signal, sentence, sizeof(sentence)));
}

#else

void gps_begin() { g_port.begin(GPS_BAUD); }

void gps_poll(uint32_t) {
  for (uint8_t i = 0; i < 64 && g_port.available() > 0; ++i) {
    g_gps.encode(static_cast<char>(g_port.read()));
  }
}

#endif

// ---- Lectura para la logica ----
ob::GpsReading gps_reading() {
  ob::GpsReading r;
  r.has_position = g_gps.location.isValid();
  r.age_ms = g_gps.location.age();
  r.lat_e6 = to_e6(g_gps.location.rawLat());
  r.lon_e6 = to_e6(g_gps.location.rawLng());

  const char mode = g_fix_mode.value()[0];
  if (mode == '3') g_is_3d = true;
  if (mode == '2') g_is_3d = false;
  r.is_3d = g_is_3d;
  return r;
}
