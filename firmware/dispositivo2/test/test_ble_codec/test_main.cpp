#include <string.h>
#include <unity.h>

#include "../vectors/ble_vectors.h"
#include "../vectors/lora_vectors.h"
#include "ble_codec.h"
#include "frame_codec.h"

using namespace ob;

void setUp(void) {}
void tearDown(void) {}

// =====================================================================
// 1. Vectores oficiales BLE: leer los bytes y volver a escribirlos
// =====================================================================
static void test_location_valid_vector(void) {
  BleLocation l;
  TEST_ASSERT_TRUE(ble_decode_location(kBleVecLocationValid, 16, &l));
  TEST_ASSERT_EQUAL_INT32(-380055000, l.lat_e7);  // -38.0055 x 10^7
  TEST_ASSERT_EQUAL_INT32(-575426000, l.lon_e7);  // -57.5426 x 10^7
  TEST_ASSERT_EQUAL_UINT16(120, l.hdop_x100);     // 1.2
  TEST_ASSERT_EQUAL_UINT8(3, l.fix);
  TEST_ASSERT_EQUAL_UINT32(1731180000u, l.ts);

  uint8_t out[kBleLocationLen];
  ble_encode_location(l, out);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kBleVecLocationValid, out, 16);
}

static void test_location_no_fix_vector(void) {
  BleLocation l;
  TEST_ASSERT_TRUE(ble_decode_location(kBleVecLocationNoFix, 16, &l));
  TEST_ASSERT_EQUAL_INT32(0, l.lat_e7);
  TEST_ASSERT_EQUAL_INT32(0, l.lon_e7);
  TEST_ASSERT_EQUAL_UINT16(kBleHdopUnknown, l.hdop_x100);
  TEST_ASSERT_EQUAL_UINT8(0, l.fix);
  TEST_ASSERT_EQUAL_UINT32(0, l.ts);

  uint8_t out[kBleLocationLen];
  ble_encode_location(l, out);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kBleVecLocationNoFix, out, 16);
}

static void test_status_normal_vector(void) {
  BleStatus s;
  TEST_ASSERT_TRUE(ble_decode_status(kBleVecStatusNormal, 8, &s));
  TEST_ASSERT_EQUAL_UINT8(87, s.battery_pct);
  TEST_ASSERT_EQUAL_INT(-92, s.rssi_dbm);  // 0xA4 como int8
  TEST_ASSERT_EQUAL_INT(7, s.snr_db);
  TEST_ASSERT_TRUE(s.collar_online);
  TEST_ASSERT_EQUAL_UINT16(41, s.seq);
  TEST_ASSERT_EQUAL_UINT16(3, s.age_s);

  uint8_t out[kBleStatusLen];
  ble_encode_status(s, out);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kBleVecStatusNormal, out, 8);
}

static void test_status_extreme_vector(void) {
  BleStatus s;
  TEST_ASSERT_TRUE(ble_decode_status(kBleVecStatusExtreme, 8, &s));
  TEST_ASSERT_EQUAL_UINT8(kBleBatteryUnknown, s.battery_pct);
  TEST_ASSERT_EQUAL_INT(-120, s.rssi_dbm);
  TEST_ASSERT_EQUAL_INT(-5, s.snr_db);
  TEST_ASSERT_FALSE(s.collar_online);
  TEST_ASSERT_EQUAL_UINT16(65535, s.seq);
  TEST_ASSERT_EQUAL_UINT16(65535, s.age_s);

  uint8_t out[kBleStatusLen];
  ble_encode_status(s, out);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kBleVecStatusExtreme, out, 8);
}

static void test_command_find_me_vector(void) {
  BleCommand c;
  TEST_ASSERT_TRUE(ble_decode_command(kBleVecCommandFindMe, 5, &c));
  TEST_ASSERT_EQUAL_UINT16(7, c.cmd_id);
  TEST_ASSERT_EQUAL_UINT8(kBleOpFindMe, c.opcode);
  TEST_ASSERT_EQUAL_UINT16(10, c.arg);
  TEST_ASSERT_EQUAL_UINT8(kBleResultOk, ble_validate_command(c));
}

static void test_ack_vector(void) {
  BleAck a = {7, kBleResultOk};
  uint8_t out[kBleAckLen];
  ble_encode_ack(a, out);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kBleVecAckOk, out, 3);
}

// cmd_id mayor a 255: comprueba que el u16 se escribe en little-endian
static void test_ack_cmd_id_is_little_endian(void) {
  BleAck a = {0x1234, kBleResultNoResponse};
  uint8_t out[kBleAckLen];
  ble_encode_ack(a, out);
  TEST_ASSERT_EQUAL_HEX8(0x34, out[0]);
  TEST_ASSERT_EQUAL_HEX8(0x12, out[1]);
  TEST_ASSERT_EQUAL_HEX8(0x03, out[2]);
}

// =====================================================================
// 2. COMMAND viene de la app: entrada no confiable
// =====================================================================
static void test_command_rejects_wrong_lengths(void) {
  BleCommand c;
  TEST_ASSERT_FALSE(ble_decode_command(kBleVecCommandFindMe, 0, &c));
  TEST_ASSERT_FALSE(ble_decode_command(kBleVecCommandFindMe, 4, &c));
  const uint8_t six[6] = {0x07, 0x00, 0x01, 0x0a, 0x00, 0x00};
  TEST_ASSERT_FALSE(ble_decode_command(six, 6, &c));
  TEST_ASSERT_FALSE(ble_decode_command(nullptr, 5, &c));
}

static BleCommand cmd(uint8_t op, uint16_t arg) {
  BleCommand c = {1, op, arg};
  return c;
}

static void test_validate_find_me_range(void) {
  TEST_ASSERT_EQUAL_UINT8(kBleResultOk, ble_validate_command(cmd(kBleOpFindMe, 0)));
  TEST_ASSERT_EQUAL_UINT8(kBleResultOk, ble_validate_command(cmd(kBleOpFindMe, 60)));
  TEST_ASSERT_EQUAL_UINT8(kBleResultUnsupported, ble_validate_command(cmd(kBleOpFindMe, 61)));
  TEST_ASSERT_EQUAL_UINT8(kBleResultUnsupported, ble_validate_command(cmd(kBleOpFindMe, 65535)));
}

static void test_validate_set_interval_range(void) {
  TEST_ASSERT_EQUAL_UINT8(kBleResultUnsupported, ble_validate_command(cmd(kBleOpSetInterval, 4)));
  TEST_ASSERT_EQUAL_UINT8(kBleResultOk, ble_validate_command(cmd(kBleOpSetInterval, 5)));
  TEST_ASSERT_EQUAL_UINT8(kBleResultOk, ble_validate_command(cmd(kBleOpSetInterval, 3600)));
  TEST_ASSERT_EQUAL_UINT8(kBleResultUnsupported, ble_validate_command(cmd(kBleOpSetInterval, 3601)));
}

static void test_validate_unknown_opcode(void) {
  TEST_ASSERT_EQUAL_UINT8(kBleResultUnsupported, ble_validate_command(cmd(0, 10)));
  TEST_ASSERT_EQUAL_UINT8(kBleResultUnsupported, ble_validate_command(cmd(3, 10)));
  TEST_ASSERT_EQUAL_UINT8(kBleResultUnsupported, ble_validate_command(cmd(255, 10)));
}

static void test_decode_status_location_wrong_length(void) {
  BleStatus s;
  BleLocation l;
  TEST_ASSERT_FALSE(ble_decode_status(kBleVecStatusNormal, 7, &s));
  TEST_ASSERT_FALSE(ble_decode_location(kBleVecLocationValid, 15, &l));
}

// =====================================================================
// 3. Conversiones LoRa -> BLE
// =====================================================================
static void test_fix_mapping(void) {
  uint8_t f = 99;
  TEST_ASSERT_TRUE(ble_fix_from_lora(0, &f));
  TEST_ASSERT_EQUAL_UINT8(0, f);
  TEST_ASSERT_TRUE(ble_fix_from_lora(1, &f));
  TEST_ASSERT_EQUAL_UINT8(2, f);
  TEST_ASSERT_TRUE(ble_fix_from_lora(2, &f));
  TEST_ASSERT_EQUAL_UINT8(3, f);
  TEST_ASSERT_FALSE(ble_fix_from_lora(3, &f));
}

static void test_ack_result_mapping(void) {
  TEST_ASSERT_EQUAL_UINT8(kBleResultOk, ble_result_from_lora_ack(kAckOk));
  TEST_ASSERT_EQUAL_UINT8(kBleResultUnsupported, ble_result_from_lora_ack(kAckUnsupported));
  TEST_ASSERT_EQUAL_UINT8(kBleResultUnsupported, ble_result_from_lora_ack(kAckInvalidParam));
  TEST_ASSERT_EQUAL_UINT8(kBleResultUnsupported, ble_result_from_lora_ack(kAckFailed));
  TEST_ASSERT_EQUAL_UINT8(kBleResultUnsupported, ble_result_from_lora_ack(0x7F));
}

static void test_battery_mapping(void) {
  TEST_ASSERT_EQUAL_UINT8(0, ble_battery_from_lora(0));
  TEST_ASSERT_EQUAL_UINT8(85, ble_battery_from_lora(85));
  TEST_ASSERT_EQUAL_UINT8(100, ble_battery_from_lora(100));
  TEST_ASSERT_EQUAL_UINT8(255, ble_battery_from_lora(101));  // absurdo -> desconocido
  TEST_ASSERT_EQUAL_UINT8(255, ble_battery_from_lora(0xFF));
}

static void test_age_adds_elapsed_time(void) {
  TEST_ASSERT_EQUAL_UINT16(2, ble_age_seconds(2, 0));
  TEST_ASSERT_EQUAL_UINT16(5, ble_age_seconds(2, 3));
}

static void test_age_saturates_and_never_wraps(void) {
  TEST_ASSERT_EQUAL_UINT16(65535, ble_age_seconds(kFixAgeNever, 0));     // nunca hubo fix
  TEST_ASSERT_EQUAL_UINT16(65535, ble_age_seconds(kFixAgeNever, 100));
  TEST_ASSERT_EQUAL_UINT16(65535, ble_age_seconds(65530, 100));          // satura
  TEST_ASSERT_EQUAL_UINT16(65535, ble_age_seconds(0, 70000));            // no da la vuelta
  TEST_ASSERT_EQUAL_UINT16(65535, ble_age_seconds(10, 0xFFFFFFFFu));
}

// El ejemplo de la Decision 3: la telemetria oficial convertida a LOCATION.
static void test_location_from_official_telemetry(void) {
  Frame f;
  TEST_ASSERT_EQUAL_INT(DecodeStatus::Ok,
                        decode_frame(kVecTelemetryBase, sizeof(kVecTelemetryBase), LORA_TEST_DEV_ID, &f));
  BleLocation l;
  TEST_ASSERT_TRUE(ble_location_from_telemetry(f.telemetry, 0, &l));
  TEST_ASSERT_EQUAL_INT32(-346037220, l.lat_e7);  // -34603722 x 10
  TEST_ASSERT_EQUAL_INT32(-583815920, l.lon_e7);
  TEST_ASSERT_EQUAL_UINT8(3, l.fix);              // LoRa 2 (3D) -> BLE 3
  TEST_ASSERT_EQUAL_UINT16(kBleHdopUnknown, l.hdop_x100);  // este collar no manda hdop

  const uint8_t expected[16] = {0x1C, 0xE4, 0x5F, 0xEB,    // lat_e7 LE
                                0x10, 0xAD, 0x33, 0xDD,    // lon_e7 LE
                                0xFF, 0xFF, 0x03, 0x00,    // hdop, fix, reservado
                                0x00, 0x00, 0x00, 0x00};   // ts desconocido
  uint8_t out[kBleLocationLen];
  ble_encode_location(l, out);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, out, 16);
}

static void test_location_uses_gps_quality_tlv(void) {
  Telemetry t;
  memset(&t, 0, sizeof(t));
  t.flags = 0x02;  // 3D
  t.lat_e6 = 1000000;
  t.lon_e6 = -2000000;
  t.has_gps_quality = true;
  t.sats = 9;
  t.hdop_x100 = 120;
  BleLocation l;
  TEST_ASSERT_TRUE(ble_location_from_telemetry(t, 1731180000u, &l));
  TEST_ASSERT_EQUAL_UINT16(120, l.hdop_x100);
  TEST_ASSERT_EQUAL_UINT32(1731180000u, l.ts);
}

static void test_location_no_fix_zeroes_coordinates(void) {
  Telemetry t;
  memset(&t, 0, sizeof(t));
  t.flags = 0x04;  // fix 0 (solo escucha continua), coordenadas en 0 como pide la especificacion
  BleLocation l;
  TEST_ASSERT_TRUE(ble_location_from_telemetry(t, 1731180000u, &l));
  TEST_ASSERT_EQUAL_UINT8(0, l.fix);
  TEST_ASSERT_EQUAL_INT32(0, l.lat_e7);
  TEST_ASSERT_EQUAL_INT32(0, l.lon_e7);
  TEST_ASSERT_EQUAL_UINT32(0, l.ts);  // sin fix tampoco se publica una hora
  TEST_ASSERT_EQUAL_UINT16(kBleHdopUnknown, l.hdop_x100);
}

// Sin fix pero con coordenadas: la trama se contradice. Ya no se "corrige"
// silenciosamente; no produce ninguna posicion (ver telemetry_is_plausible).
static void test_location_no_fix_with_coordinates_is_rejected(void) {
  Telemetry t;
  memset(&t, 0, sizeof(t));
  t.flags = 0x04;
  t.lat_e6 = 5000000;
  t.lon_e6 = 5000000;
  BleLocation l;
  TEST_ASSERT_FALSE(ble_location_from_telemetry(t, 1731180000u, &l));
  TEST_ASSERT_EQUAL_INT32(0, l.lat_e7);
  TEST_ASSERT_EQUAL_INT32(0, l.lon_e7);
}

static void test_location_rejects_absurd_data(void) {
  Telemetry t;
  BleLocation l;

  memset(&t, 0, sizeof(t));
  t.flags = 0x03;  // FIX = 3: no existe en LoRa
  TEST_ASSERT_FALSE(ble_location_from_telemetry(t, 0, &l));

  memset(&t, 0, sizeof(t));
  t.flags = 0x02;
  t.lat_e6 = 90000001;  // latitud > 90
  TEST_ASSERT_FALSE(ble_location_from_telemetry(t, 0, &l));
  TEST_ASSERT_EQUAL_UINT8(0, l.fix);

  memset(&t, 0, sizeof(t));
  t.flags = 0x02;
  t.lon_e6 = -180000001;  // longitud < -180
  TEST_ASSERT_FALSE(ble_location_from_telemetry(t, 0, &l));

  memset(&t, 0, sizeof(t));
  t.flags = 0x02;
  t.lat_e6 = 0x7FFFFFFF;  // extremo: no debe desbordar al multiplicar
  TEST_ASSERT_FALSE(ble_location_from_telemetry(t, 0, &l));

  memset(&t, 0, sizeof(t));
  t.flags = 0x02;
  t.lat_e6 = 90000000;    // limites exactos: validos
  t.lon_e6 = -180000000;
  TEST_ASSERT_TRUE(ble_location_from_telemetry(t, 0, &l));
  TEST_ASSERT_EQUAL_INT32(900000000, l.lat_e7);
  TEST_ASSERT_EQUAL_INT32(-1800000000, l.lon_e7);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_location_valid_vector);
  RUN_TEST(test_location_no_fix_vector);
  RUN_TEST(test_status_normal_vector);
  RUN_TEST(test_status_extreme_vector);
  RUN_TEST(test_command_find_me_vector);
  RUN_TEST(test_ack_vector);
  RUN_TEST(test_ack_cmd_id_is_little_endian);
  RUN_TEST(test_command_rejects_wrong_lengths);
  RUN_TEST(test_validate_find_me_range);
  RUN_TEST(test_validate_set_interval_range);
  RUN_TEST(test_validate_unknown_opcode);
  RUN_TEST(test_decode_status_location_wrong_length);
  RUN_TEST(test_fix_mapping);
  RUN_TEST(test_ack_result_mapping);
  RUN_TEST(test_battery_mapping);
  RUN_TEST(test_age_adds_elapsed_time);
  RUN_TEST(test_age_saturates_and_never_wraps);
  RUN_TEST(test_location_from_official_telemetry);
  RUN_TEST(test_location_uses_gps_quality_tlv);
  RUN_TEST(test_location_no_fix_zeroes_coordinates);
  RUN_TEST(test_location_no_fix_with_coordinates_is_rejected);
  RUN_TEST(test_location_rejects_absurd_data);
  return UNITY_END();
}
