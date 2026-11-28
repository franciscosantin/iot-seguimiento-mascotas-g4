// GPS simulado y bateria: formato y suma de control de las sentencias NMEA, recorrido de
// la ruta, y conversion de la lectura analogica a porcentaje.
#include <stdlib.h>
#include <string.h>
#include <unity.h>

#include "battery.h"
#include "nmea_route.h"

using namespace ob;

void setUp(void) {}
void tearDown(void) {}

// Verifica "$...*CS\r\n" recalculando la suma de control.
static bool checksum_ok(const char* s, size_t n) {
  if (n < 9 || s[0] != '$' || s[n - 2] != '\r' || s[n - 1] != '\n' || s[n - 5] != '*') return false;
  unsigned sum = 0;
  for (size_t i = 1; i < n - 5; ++i) sum ^= static_cast<unsigned char>(s[i]);
  char expected[3];
  snprintf(expected, sizeof(expected), "%02X", sum);
  return s[n - 4] == expected[0] && s[n - 3] == expected[1];
}

// Lee un campo "ddmm.mmmmm" como lo hace un receptor: grados + minutos / 60, en grados x 10^6.
static long field_to_e6(const char* field, int deg_digits) {
  char deg[4] = {0};
  memcpy(deg, field, deg_digits);
  const double minutes = atof(field + deg_digits);
  return atol(deg) * 1000000L + static_cast<long>(minutes / 60.0 * 1e6 + 0.5);
}

// ---- Sentencias ----
static void test_gga_with_fix_at_the_reference_point(void) {
  char s[kNmeaMaxLen];
  const RoutePoint p = {-34603722, -58381592};
  const size_t n = nmea_gga(p, 3723, true, s, sizeof(s));
  TEST_ASSERT_TRUE(n > 0);
  TEST_ASSERT_TRUE(checksum_ok(s, n));
  TEST_ASSERT_TRUE(strncmp(s, "$GPGGA,010203.00,3436.22332,S,05822.89552,W,1,08,", 49) == 0);
}

static void test_gga_roundtrip_is_within_one_microdegree(void) {
  srand(7);
  for (int i = 0; i < 2000; ++i) {
    RoutePoint p;
    p.lat_e6 = (rand() % 18000 - 9000) * 10000 + rand() % 10000;
    p.lon_e6 = (rand() % 36000 - 18000) * 10000 + rand() % 10000;
    char s[kNmeaMaxLen];
    const size_t n = nmea_gga(p, static_cast<uint32_t>(i), true, s, sizeof(s));
    TEST_ASSERT_TRUE(checksum_ok(s, n));

    const char* lat = s + 17;
    const char* lon = lat + 13;
    long lat_e6 = field_to_e6(lat, 2);
    long lon_e6 = field_to_e6(lon, 3);
    if (lat[11] == 'S') lat_e6 = -lat_e6;
    if (lon[12] == 'W') lon_e6 = -lon_e6;
    TEST_ASSERT_TRUE(labs(lat_e6 - p.lat_e6) <= 1);
    TEST_ASSERT_TRUE(labs(lon_e6 - p.lon_e6) <= 1);
  }
}

static void test_gga_without_fix_has_no_position(void) {
  char s[kNmeaMaxLen];
  const RoutePoint p = {-34603722, -58381592};
  const size_t n = nmea_gga(p, 0, false, s, sizeof(s));
  TEST_ASSERT_TRUE(checksum_ok(s, n));
  TEST_ASSERT_TRUE(strncmp(s, "$GPGGA,000000.00,,,,,0,00,", 26) == 0);
}

static void test_gsa_reports_fix_mode(void) {
  char s[kNmeaMaxLen];
  size_t n = nmea_gsa(true, s, sizeof(s));
  TEST_ASSERT_TRUE(checksum_ok(s, n));
  TEST_ASSERT_TRUE(strncmp(s, "$GPGSA,A,3,", 11) == 0);
  n = nmea_gsa(false, s, sizeof(s));
  TEST_ASSERT_TRUE(checksum_ok(s, n));
  TEST_ASSERT_TRUE(strncmp(s, "$GPGSA,A,1,", 11) == 0);
}

static void test_small_buffer_returns_zero(void) {
  char s[20];
  const RoutePoint p = {1, 1};
  TEST_ASSERT_EQUAL_UINT32(0, nmea_gga(p, 0, true, s, sizeof(s)));
  TEST_ASSERT_EQUAL_UINT32(0, nmea_gsa(true, s, sizeof(s)));
}

// ---- Ruta ----
static void test_route_starts_at_the_official_vector_point(void) {
  const RoutePoint p = route_position(kDefaultRoute, kDefaultRouteLen, 30, 0);
  TEST_ASSERT_EQUAL_INT32(-34603722, p.lat_e6);
  TEST_ASSERT_EQUAL_INT32(-58381592, p.lon_e6);
}

static void test_route_interpolates_and_loops(void) {
  const RoutePoint route[] = {{0, 0}, {1000, -2000}, {1000, 0}};
  RoutePoint p = route_position(route, 3, 10, 5);
  TEST_ASSERT_EQUAL_INT32(500, p.lat_e6);
  TEST_ASSERT_EQUAL_INT32(-1000, p.lon_e6);
  p = route_position(route, 3, 10, 10);
  TEST_ASSERT_EQUAL_INT32(1000, p.lat_e6);
  TEST_ASSERT_EQUAL_INT32(-2000, p.lon_e6);
  p = route_position(route, 3, 10, 25);  // volviendo del ultimo punto al primero
  TEST_ASSERT_EQUAL_INT32(500, p.lat_e6);
  TEST_ASSERT_EQUAL_INT32(0, p.lon_e6);
  p = route_position(route, 3, 10, 30);
  TEST_ASSERT_EQUAL_INT32(0, p.lat_e6);
}

static void test_route_degenerate_inputs(void) {
  const RoutePoint one[] = {{5, 6}};
  TEST_ASSERT_EQUAL_INT32(5, route_position(one, 1, 10, 99).lat_e6);
  TEST_ASSERT_EQUAL_INT32(5, route_position(one, 1, 0, 99).lat_e6);
  TEST_ASSERT_EQUAL_INT32(0, route_position(nullptr, 0, 10, 99).lat_e6);
}

// ---- Bateria ----
static void test_battery_percentage(void) {
  TEST_ASSERT_EQUAL_UINT8(0, battery_pct_from_adc(0, 0, 1023));
  TEST_ASSERT_EQUAL_UINT8(50, battery_pct_from_adc(512, 0, 1023));
  TEST_ASSERT_EQUAL_UINT8(100, battery_pct_from_adc(1023, 0, 1023));
  TEST_ASSERT_EQUAL_UINT8(0, battery_pct_from_adc(600, 614, 860));
  TEST_ASSERT_EQUAL_UINT8(100, battery_pct_from_adc(900, 614, 860));
  TEST_ASSERT_EQUAL_UINT8(50, battery_pct_from_adc(737, 614, 860));
  TEST_ASSERT_EQUAL_UINT8(kBatteryPctUnknown, battery_pct_from_adc(500, 800, 800));
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_gga_with_fix_at_the_reference_point);
  RUN_TEST(test_gga_roundtrip_is_within_one_microdegree);
  RUN_TEST(test_gga_without_fix_has_no_position);
  RUN_TEST(test_gsa_reports_fix_mode);
  RUN_TEST(test_small_buffer_returns_zero);
  RUN_TEST(test_route_starts_at_the_official_vector_point);
  RUN_TEST(test_route_interpolates_and_loops);
  RUN_TEST(test_route_degenerate_inputs);
  RUN_TEST(test_battery_percentage);
  return UNITY_END();
}
