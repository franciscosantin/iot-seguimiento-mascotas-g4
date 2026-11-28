// Todo con enteros y sin printf: en el Nano no hay punto flotante por hardware y la memoria
// de programa es poca. Las coordenadas van en el formato NMEA ddmm.mmmmm.
#include "nmea_route.h"

namespace ob {

const RoutePoint kDefaultRoute[] = {
    {-34603722, -58381592}, {-34603722, -58380300}, {-34604700, -58380300},
    {-34604700, -58382900}, {-34602800, -58382900}, {-34602800, -58381592},
};
const uint8_t kDefaultRouteLen = sizeof(kDefaultRoute) / sizeof(kDefaultRoute[0]);

namespace {

// ---- Escritor de sentencias sobre un buffer fijo ----
class Sentence {
 public:
  Sentence(char* out, size_t cap) : out_(out), cap_(cap), n_(0), ok_(cap > 0) {}

  void ch(char c) {
    if (n_ + 1 < cap_) {
      out_[n_++] = c;
    } else {
      ok_ = false;
    }
  }

  void str(const char* s) {
    while (*s != '\0') ch(*s++);
  }

  // Numero con ancho fijo, completado con ceros a la izquierda.
  void num(uint32_t v, uint8_t digits) {
    char tmp[10];
    for (uint8_t i = digits; i > 0; --i) {
      tmp[i - 1] = static_cast<char>('0' + v % 10);
      v /= 10;
    }
    for (uint8_t i = 0; i < digits; ++i) ch(tmp[i]);
  }

  // Agrega "*CS\r\n": la suma es el XOR de todo lo que hay entre '$' y '*'.
  size_t finish() {
    uint8_t sum = 0;
    for (size_t i = 1; i < n_; ++i) sum ^= static_cast<uint8_t>(out_[i]);
    const char* hex = "0123456789ABCDEF";
    ch('*');
    ch(hex[sum >> 4]);
    ch(hex[sum & 0x0F]);
    ch('\r');
    ch('\n');
    if (!ok_) return 0;
    out_[n_] = '\0';
    return n_;
  }

 private:
  char* out_;
  size_t cap_;
  size_t n_;
  bool ok_;
};

void put_time(Sentence* s, uint32_t t_s) {
  const uint32_t day_s = t_s % 86400;
  s->num(day_s / 3600, 2);
  s->num(day_s / 60 % 60, 2);
  s->num(day_s % 60, 2);
  s->str(".00");
}

// Grados x 10^6 -> "ddmm.mmmmm,H" (o "dddmm.mmmmm,H" para la longitud).
void put_coord(Sentence* s, int32_t v_e6, uint8_t deg_digits, char positive, char negative) {
  const uint32_t a = v_e6 < 0 ? 0u - static_cast<uint32_t>(v_e6) : static_cast<uint32_t>(v_e6);
  const uint32_t minutes_e6 = a % 1000000 * 60;
  s->num(a / 1000000, deg_digits);
  s->num(minutes_e6 / 1000000, 2);
  s->ch('.');
  s->num(minutes_e6 % 1000000 / 10, 5);
  s->ch(',');
  s->ch(v_e6 < 0 ? negative : positive);
}

int32_t interpolate(int32_t a, int32_t b, uint8_t step, uint8_t steps) {
  const int32_t d = b - a;
  return a + d / steps * step + d % steps * step / steps;
}

}  // namespace

RoutePoint route_position(const RoutePoint* route, uint8_t count, uint8_t seconds_per_leg,
                          uint32_t t_s) {
  RoutePoint p = {0, 0};
  if (route == nullptr || count == 0) return p;
  if (count == 1 || seconds_per_leg == 0) return route[0];

  const uint32_t t = t_s % (static_cast<uint32_t>(count) * seconds_per_leg);
  const uint8_t leg = static_cast<uint8_t>(t / seconds_per_leg);
  const uint8_t step = static_cast<uint8_t>(t % seconds_per_leg);
  const RoutePoint& from = route[leg];
  const RoutePoint& to = route[(leg + 1) % count];
  p.lat_e6 = interpolate(from.lat_e6, to.lat_e6, step, seconds_per_leg);
  p.lon_e6 = interpolate(from.lon_e6, to.lon_e6, step, seconds_per_leg);
  return p;
}

// ---- Sentencias ----
size_t nmea_gga(const RoutePoint& p, uint32_t t_s, bool has_fix, char* out, size_t cap) {
  Sentence s(out, cap);
  s.str("$GPGGA,");
  put_time(&s, t_s);
  s.ch(',');
  if (has_fix) {
    put_coord(&s, p.lat_e6, 2, 'N', 'S');
    s.ch(',');
    put_coord(&s, p.lon_e6, 3, 'E', 'W');
    s.str(",1,08,1.0,25.0,M,0.0,M,,");
  } else {
    s.str(",,,,0,00,99.9,,M,,M,,");
  }
  return s.finish();
}

size_t nmea_gsa(bool has_fix, char* out, size_t cap) {
  Sentence s(out, cap);
  s.str(has_fix ? "$GPGSA,A,3,01,02,03,04,05,06,07,08,,,,,1.5,1.0,1.2"
                : "$GPGSA,A,1,,,,,,,,,,,,,99.9,99.9,99.9");
  return s.finish();
}

}  // namespace ob
