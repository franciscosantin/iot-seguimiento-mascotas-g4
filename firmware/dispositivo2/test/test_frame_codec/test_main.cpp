#include <stdlib.h>
#include <string.h>
#include <unity.h>

#include "../vectors/lora_vectors.h"
#include "bytes.h"
#include "crc16.h"
#include "frame_codec.h"

using namespace ob;

void setUp(void) {}
void tearDown(void) {}

// ---- helpers ----
static DecodeStatus dec(const uint8_t* b, size_t n, Frame* f) {
  return decode_frame(b, n, LORA_TEST_DEV_ID, f);
}

// Recalcula el CRC de una trama modificada a mano (para probar los pasos
// posteriores al CRC sin que el CRC invalido tape el error).
static void reseal(uint8_t* f, size_t len) {
  wr_be16(f + len - 2, crc16_ccitt_false(f + 2, len - 4));
}

#define VEC_LEN(v) sizeof(v)

// =====================================================================
// 1. Vectores oficiales: deben decodificar con los campos esperados
// =====================================================================
static void test_decode_telemetry_base(void) {
  Frame f;
  TEST_ASSERT_EQUAL_INT(DecodeStatus::Ok, dec(kVecTelemetryBase, VEC_LEN(kVecTelemetryBase), &f));
  TEST_ASSERT_EQUAL_UINT8(FrameType::Telemetry, f.type);
  TEST_ASSERT_EQUAL_HEX16(0x0401, f.dev_id);
  TEST_ASSERT_EQUAL_UINT16(1, f.telemetry.seq);
  TEST_ASSERT_EQUAL_HEX8(0x06, f.telemetry.flags);
  TEST_ASSERT_EQUAL_UINT8(2, f.telemetry.fix());  // 3D
  TEST_ASSERT_TRUE(f.telemetry.continuous_listen());
  TEST_ASSERT_FALSE(f.telemetry.power_save());
  TEST_ASSERT_FALSE(f.telemetry.reboot());
  TEST_ASSERT_EQUAL_INT32(-34603722, f.telemetry.lat_e6);
  TEST_ASSERT_EQUAL_INT32(-58381592, f.telemetry.lon_e6);
  TEST_ASSERT_EQUAL_UINT8(85, f.telemetry.battery_pct);
  TEST_ASSERT_EQUAL_UINT16(2, f.telemetry.fix_age_s);
  TEST_ASSERT_FALSE(f.telemetry.has_fw_version);
  TEST_ASSERT_FALSE(f.telemetry.has_gps_quality);
  TEST_ASSERT_EQUAL_HEX16(kHdopUnknown, f.telemetry.hdop_x100);
}

static void test_decode_telemetry_no_fix(void) {
  Frame f;
  TEST_ASSERT_EQUAL_INT(DecodeStatus::Ok, dec(kVecTelemetryNoFix, VEC_LEN(kVecTelemetryNoFix), &f));
  TEST_ASSERT_EQUAL_UINT16(2, f.telemetry.seq);
  TEST_ASSERT_EQUAL_UINT8(0, f.telemetry.fix());
  TEST_ASSERT_EQUAL_INT32(0, f.telemetry.lat_e6);
  TEST_ASSERT_EQUAL_INT32(0, f.telemetry.lon_e6);
  TEST_ASSERT_EQUAL_UINT8(84, f.telemetry.battery_pct);
  TEST_ASSERT_EQUAL_HEX16(kFixAgeNever, f.telemetry.fix_age_s);
}

static void test_decode_telemetry_reboot_with_fw(void) {
  Frame f;
  TEST_ASSERT_EQUAL_INT(DecodeStatus::Ok,
                        dec(kVecTelemetryReboot, VEC_LEN(kVecTelemetryReboot), &f));
  TEST_ASSERT_EQUAL_UINT16(0, f.telemetry.seq);
  TEST_ASSERT_TRUE(f.telemetry.reboot());
  TEST_ASSERT_EQUAL_UINT8(100, f.telemetry.battery_pct);
  TEST_ASSERT_TRUE(f.telemetry.has_fw_version);
  TEST_ASSERT_EQUAL_UINT8(1, f.telemetry.fw_major);
  TEST_ASSERT_EQUAL_UINT8(0, f.telemetry.fw_minor);
  TEST_ASSERT_EQUAL_UINT8(0, f.telemetry.fw_patch);
}

static void test_decode_commands(void) {
  Frame f;
  TEST_ASSERT_EQUAL_INT(DecodeStatus::Ok, dec(kVecSetInterval15, VEC_LEN(kVecSetInterval15), &f));
  TEST_ASSERT_EQUAL_UINT8(FrameType::Command, f.type);
  TEST_ASSERT_EQUAL_UINT8(1, f.command.cmd_id);
  TEST_ASSERT_EQUAL_UINT8(kCmdSetInterval, f.command.cmd_code);
  TEST_ASSERT_EQUAL_UINT8(2, f.command.plen);
  TEST_ASSERT_EQUAL_UINT16(15, rd_be16(f.command.params));

  TEST_ASSERT_EQUAL_INT(DecodeStatus::Ok, dec(kVecFindMe10, VEC_LEN(kVecFindMe10), &f));
  TEST_ASSERT_EQUAL_UINT8(2, f.command.cmd_id);
  TEST_ASSERT_EQUAL_UINT8(kCmdFindMe, f.command.cmd_code);
  TEST_ASSERT_EQUAL_UINT8(1, f.command.plen);
  TEST_ASSERT_EQUAL_UINT8(10, f.command.params[0]);

  TEST_ASSERT_EQUAL_INT(DecodeStatus::Ok, dec(kVecFindMe0, VEC_LEN(kVecFindMe0), &f));
  TEST_ASSERT_EQUAL_UINT8(3, f.command.cmd_id);
  TEST_ASSERT_EQUAL_UINT8(0, f.command.params[0]);

  TEST_ASSERT_EQUAL_INT(DecodeStatus::Ok,
                        dec(kVecRequestTelemetry, VEC_LEN(kVecRequestTelemetry), &f));
  TEST_ASSERT_EQUAL_UINT8(4, f.command.cmd_id);
  TEST_ASSERT_EQUAL_UINT8(kCmdRequestTelemetry, f.command.cmd_code);
  TEST_ASSERT_EQUAL_UINT8(0, f.command.plen);
}

static void test_decode_ack(void) {
  Frame f;
  TEST_ASSERT_EQUAL_INT(DecodeStatus::Ok, dec(kVecAckFindMe, VEC_LEN(kVecAckFindMe), &f));
  TEST_ASSERT_EQUAL_UINT8(FrameType::Ack, f.type);
  TEST_ASSERT_EQUAL_UINT8(2, f.ack.cmd_id);
  TEST_ASSERT_EQUAL_UINT8(kCmdFindMe, f.ack.cmd_code);
  TEST_ASSERT_EQUAL_UINT8(kAckOk, f.ack.result);
}

// =====================================================================
// 2. Codificacion: debe producir EXACTAMENTE los bytes oficiales
// =====================================================================
static void test_encode_commands_match_vectors(void) {
  uint8_t out[kMaxFrameLen];
  Command c;

  memset(&c, 0, sizeof(c));
  c.cmd_id = 1; c.cmd_code = kCmdSetInterval; c.plen = 2;
  wr_be16(c.params, 15);
  TEST_ASSERT_EQUAL_UINT32(VEC_LEN(kVecSetInterval15), encode_command(0x0401, c, out, sizeof(out)));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecSetInterval15, out, VEC_LEN(kVecSetInterval15));

  memset(&c, 0, sizeof(c));
  c.cmd_id = 2; c.cmd_code = kCmdFindMe; c.plen = 1; c.params[0] = 10;
  TEST_ASSERT_EQUAL_UINT32(VEC_LEN(kVecFindMe10), encode_command(0x0401, c, out, sizeof(out)));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecFindMe10, out, VEC_LEN(kVecFindMe10));

  memset(&c, 0, sizeof(c));
  c.cmd_id = 3; c.cmd_code = kCmdFindMe; c.plen = 1; c.params[0] = 0;
  TEST_ASSERT_EQUAL_UINT32(VEC_LEN(kVecFindMe0), encode_command(0x0401, c, out, sizeof(out)));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecFindMe0, out, VEC_LEN(kVecFindMe0));

  memset(&c, 0, sizeof(c));
  c.cmd_id = 4; c.cmd_code = kCmdRequestTelemetry; c.plen = 0;
  TEST_ASSERT_EQUAL_UINT32(VEC_LEN(kVecRequestTelemetry), encode_command(0x0401, c, out, sizeof(out)));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecRequestTelemetry, out, VEC_LEN(kVecRequestTelemetry));
}

static void test_encode_ack_matches_vector(void) {
  uint8_t out[kMaxFrameLen];
  Ack a = {2, kCmdFindMe, kAckOk};
  TEST_ASSERT_EQUAL_UINT32(VEC_LEN(kVecAckFindMe), encode_ack(0x0401, a, out, sizeof(out)));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecAckFindMe, out, VEC_LEN(kVecAckFindMe));
}

static void test_encode_telemetry_matches_vectors(void) {
  uint8_t out[kMaxFrameLen];
  Telemetry t;

  memset(&t, 0, sizeof(t));
  t.seq = 1; t.flags = 0x06; t.lat_e6 = -34603722; t.lon_e6 = -58381592;
  t.battery_pct = 85; t.fix_age_s = 2;
  TEST_ASSERT_EQUAL_UINT32(VEC_LEN(kVecTelemetryBase), encode_telemetry(0x0401, t, out, sizeof(out)));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecTelemetryBase, out, VEC_LEN(kVecTelemetryBase));

  memset(&t, 0, sizeof(t));
  t.seq = 2; t.flags = 0x04; t.battery_pct = 84; t.fix_age_s = kFixAgeNever;
  TEST_ASSERT_EQUAL_UINT32(VEC_LEN(kVecTelemetryNoFix), encode_telemetry(0x0401, t, out, sizeof(out)));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecTelemetryNoFix, out, VEC_LEN(kVecTelemetryNoFix));

  memset(&t, 0, sizeof(t));
  t.seq = 0; t.flags = 0x16; t.lat_e6 = -34603722; t.lon_e6 = -58381592;
  t.battery_pct = 100; t.fix_age_s = 0;
  t.has_fw_version = true; t.fw_major = 1; t.fw_minor = 0; t.fw_patch = 0;
  TEST_ASSERT_EQUAL_UINT32(VEC_LEN(kVecTelemetryReboot), encode_telemetry(0x0401, t, out, sizeof(out)));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecTelemetryReboot, out, VEC_LEN(kVecTelemetryReboot));
}

static void test_telemetry_roundtrip_with_both_tlvs(void) {
  uint8_t out[kMaxFrameLen];
  Telemetry t;
  memset(&t, 0, sizeof(t));
  t.seq = 65535; t.flags = 0x05; t.lat_e6 = 12345678; t.lon_e6 = -87654321;
  t.battery_pct = 42; t.fix_age_s = 7;
  t.has_fw_version = true; t.fw_major = 2; t.fw_minor = 1; t.fw_patch = 5;
  t.has_gps_quality = true; t.sats = 7; t.hdop_x100 = 120;

  const size_t n = encode_telemetry(0x0401, t, out, sizeof(out));
  TEST_ASSERT_EQUAL_UINT32(33, n);

  Frame f;
  TEST_ASSERT_EQUAL_INT(DecodeStatus::Ok, dec(out, n, &f));
  TEST_ASSERT_EQUAL_UINT16(65535, f.telemetry.seq);
  TEST_ASSERT_EQUAL_INT32(12345678, f.telemetry.lat_e6);
  TEST_ASSERT_EQUAL_INT32(-87654321, f.telemetry.lon_e6);
  TEST_ASSERT_TRUE(f.telemetry.has_fw_version);
  TEST_ASSERT_EQUAL_UINT8(5, f.telemetry.fw_patch);
  TEST_ASSERT_TRUE(f.telemetry.has_gps_quality);
  TEST_ASSERT_EQUAL_UINT8(7, f.telemetry.sats);
  TEST_ASSERT_EQUAL_UINT16(120, f.telemetry.hdop_x100);
}

static void test_encode_rejects_small_capacity_or_bad_input(void) {
  uint8_t out[kMaxFrameLen];
  Command c;
  memset(&c, 0, sizeof(c));
  c.plen = 1;
  TEST_ASSERT_EQUAL_UINT32(0, encode_command(0x0401, c, out, 5));
  c.plen = static_cast<uint8_t>(kMaxCmdParams + 1);
  TEST_ASSERT_EQUAL_UINT32(0, encode_command(0x0401, c, out, sizeof(out)));

  Telemetry t;
  memset(&t, 0, sizeof(t));
  TEST_ASSERT_EQUAL_UINT32(0, encode_telemetry(0x0401, t, out, kTelemetryBaseLen - 1));
  Ack a = {0, 0, 0};
  TEST_ASSERT_EQUAL_UINT32(0, encode_ack(0x0401, a, out, 11));
}

// =====================================================================
// 3. Casos negativos: un paso de validacion por vez
// =====================================================================
static void test_reject_bad_sync(void) {
  uint8_t f[sizeof(kVecTelemetryBase)];
  memcpy(f, kVecTelemetryBase, sizeof(f));
  f[0] = 0xAB;
  Frame fr;
  TEST_ASSERT_EQUAL_INT(DecodeStatus::BadSync, dec(f, sizeof(f), &fr));
  TEST_ASSERT_EQUAL_INT(DecodeStatus::BadSync, dec(f, 1, &fr));
}

static void test_reject_bad_version(void) {
  uint8_t f[sizeof(kVecTelemetryBase)];
  memcpy(f, kVecTelemetryBase, sizeof(f));
  f[2] = 0x02;
  Frame fr;
  TEST_ASSERT_EQUAL_INT(DecodeStatus::BadVersion, dec(f, sizeof(f), &fr));
}

static void test_reject_bad_length(void) {
  Frame fr;
  // LEN no coincide con los bytes recibidos (trama truncada)
  TEST_ASSERT_EQUAL_INT(DecodeStatus::BadLength,
                        dec(kVecTelemetryBase, sizeof(kVecTelemetryBase) - 1, &fr));
  // LEN fuera de rango (< 12) aunque coincida con n
  uint8_t f[11] = {0xAA, 0x55, 0x01, 0x01, 11, 0x04, 0x01, 0, 0, 0, 0};
  TEST_ASSERT_EQUAL_INT(DecodeStatus::BadLength, dec(f, sizeof(f), &fr));
  // Trama demasiado corta para tener campo LEN
  TEST_ASSERT_EQUAL_INT(DecodeStatus::BadLength, dec(kVecTelemetryBase, 4, &fr));
}

static void test_reject_bad_crc(void) {
  uint8_t f[sizeof(kVecTelemetryBase)];
  memcpy(f, kVecTelemetryBase, sizeof(f));
  f[10] ^= 0x01;  // un bit alterado en LAT
  Frame fr;
  TEST_ASSERT_EQUAL_INT(DecodeStatus::BadCrc, dec(f, sizeof(f), &fr));
}

static void test_reject_unknown_type(void) {
  uint8_t f[sizeof(kVecFindMe10)];
  memcpy(f, kVecFindMe10, sizeof(f));
  f[3] = 0x09;
  reseal(f, sizeof(f));
  Frame fr;
  TEST_ASSERT_EQUAL_INT(DecodeStatus::UnknownType, dec(f, sizeof(f), &fr));
}

static void test_reject_wrong_dev_id(void) {
  Frame fr;
  TEST_ASSERT_EQUAL_INT(
      DecodeStatus::WrongDevId,
      decode_frame(kVecTelemetryBase, sizeof(kVecTelemetryBase), 0x0701, &fr));
}

static void test_reject_telemetry_too_short(void) {
  uint8_t f[12] = {0xAA, 0x55, 0x01, 0x01, 12, 0x04, 0x01, 0, 0, 0, 0, 0};
  reseal(f, sizeof(f));
  Frame fr;
  TEST_ASSERT_EQUAL_INT(DecodeStatus::Malformed, dec(f, sizeof(f), &fr));
}

static void test_reject_tlv_overflowing_frame(void) {
  uint8_t f[sizeof(kVecTelemetryReboot)];
  memcpy(f, kVecTelemetryReboot, sizeof(f));
  f[22] = 9;  // el TLV declara 9 bytes pero solo quedan 3
  reseal(f, sizeof(f));
  Frame fr;
  TEST_ASSERT_EQUAL_INT(DecodeStatus::Malformed, dec(f, sizeof(f), &fr));
}

static void test_reject_dangling_tlv_byte(void) {
  uint8_t f[24];
  memcpy(f, kVecTelemetryBase, 21);
  f[21] = 0x40;  // un unico byte suelto: no alcanza para [T][L]
  f[4] = 24;
  reseal(f, sizeof(f));
  Frame fr;
  TEST_ASSERT_EQUAL_INT(DecodeStatus::Malformed, dec(f, sizeof(f), &fr));
}

static void test_reject_command_plen_mismatch(void) {
  uint8_t f[sizeof(kVecFindMe10)];
  memcpy(f, kVecFindMe10, sizeof(f));
  f[9] = 2;  // dice 2 bytes de parametros, pero LEN solo da para 1
  reseal(f, sizeof(f));
  Frame fr;
  TEST_ASSERT_EQUAL_INT(DecodeStatus::Malformed, dec(f, sizeof(f), &fr));
}

static void test_reject_ack_wrong_length(void) {
  uint8_t f[13];
  memcpy(f, kVecAckFindMe, 10);
  f[10] = 0x00;  // byte extra: un ACK mide exactamente 12
  f[4] = 13;
  reseal(f, sizeof(f));
  Frame fr;
  TEST_ASSERT_EQUAL_INT(DecodeStatus::Malformed, dec(f, sizeof(f), &fr));
}

// =====================================================================
// 4. Extensibilidad: TLV desconocidos no rompen nada
// =====================================================================
static void test_unknown_tlv_is_skipped(void) {
  uint8_t f[27];
  memcpy(f, kVecTelemetryBase, 21);
  f[21] = 0x40;  // rango propio de otro grupo
  f[22] = 2;
  f[23] = 0xAA;
  f[24] = 0xBB;
  f[4] = 27;
  reseal(f, sizeof(f));
  Frame fr;
  TEST_ASSERT_EQUAL_INT(DecodeStatus::Ok, dec(f, sizeof(f), &fr));
  TEST_ASSERT_EQUAL_UINT16(1, fr.telemetry.seq);
  TEST_ASSERT_FALSE(fr.telemetry.has_fw_version);
}

static void test_known_tlv_with_unexpected_length_is_ignored(void) {
  uint8_t f[27];
  memcpy(f, kVecTelemetryBase, 21);
  f[21] = kTlvFwVersion;
  f[22] = 2;  // FW_VERSION deberia tener L=3
  f[23] = 0x01;
  f[24] = 0x02;
  f[4] = 27;
  reseal(f, sizeof(f));
  Frame fr;
  TEST_ASSERT_EQUAL_INT(DecodeStatus::Ok, dec(f, sizeof(f), &fr));
  TEST_ASSERT_FALSE(fr.telemetry.has_fw_version);
}

// =====================================================================
// 4b. Validacion semantica de los datos
// =====================================================================
static void test_plausible_telemetry(void) {
  Telemetry t;
  memset(&t, 0, sizeof(t));
  t.flags = 0x02;  // 3D
  t.lat_e6 = kMaxLatE6;
  t.lon_e6 = -kMaxLonE6;
  TEST_ASSERT_TRUE(telemetry_is_plausible(t));  // limites exactos: validos

  t.lat_e6 = kMaxLatE6 + 1;
  TEST_ASSERT_FALSE(telemetry_is_plausible(t));
  t.lat_e6 = 0;
  t.lon_e6 = kMaxLonE6 + 1;
  TEST_ASSERT_FALSE(telemetry_is_plausible(t));

  t.lon_e6 = 0;
  t.flags = 0x03;  // FIX = 3 no existe
  TEST_ASSERT_FALSE(telemetry_is_plausible(t));

  t.flags = 0x04;  // sin fix: las coordenadas se ignoran aunque sean absurdas
  t.lat_e6 = 2000000000;
  TEST_ASSERT_TRUE(telemetry_is_plausible(t));
}

// =====================================================================
// 5. Robustez: entradas al azar no deben romper nada (corre con ASan/UBSan)
// =====================================================================
static uint32_t lcg_state = 12345;
static uint8_t rnd8(void) {
  lcg_state = lcg_state * 1664525u + 1013904223u;
  return static_cast<uint8_t>(lcg_state >> 24);
}

static void test_fuzz_decode_never_crashes(void) {
  for (int iter = 0; iter < 20000; ++iter) {
    const size_t n = rnd8() % 71;
    // Buffer del tamano exacto en el heap: ASan detecta cualquier lectura de mas.
    uint8_t* b = static_cast<uint8_t*>(malloc(n == 0 ? 1 : n));
    for (size_t i = 0; i < n; ++i) b[i] = rnd8();
    // La mitad de las veces forzamos un encabezado plausible para llegar mas profundo.
    if (n >= 7 && (iter & 1)) {
      b[0] = kSync0; b[1] = kSync1; b[2] = kProtoVersion;
      b[3] = static_cast<uint8_t>(1 + rnd8() % 3);
      b[4] = static_cast<uint8_t>(n);
      wr_be16(b + 5, LORA_TEST_DEV_ID);
      if (n >= kMinFrameLen && (iter & 2)) reseal(b, n);  // CRC valido: ejercita el paso 7
    }
    Frame fr;
    (void)dec(b, n, &fr);
    free(b);
  }
  TEST_ASSERT_TRUE(true);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_decode_telemetry_base);
  RUN_TEST(test_decode_telemetry_no_fix);
  RUN_TEST(test_decode_telemetry_reboot_with_fw);
  RUN_TEST(test_decode_commands);
  RUN_TEST(test_decode_ack);
  RUN_TEST(test_encode_commands_match_vectors);
  RUN_TEST(test_encode_ack_matches_vector);
  RUN_TEST(test_encode_telemetry_matches_vectors);
  RUN_TEST(test_telemetry_roundtrip_with_both_tlvs);
  RUN_TEST(test_encode_rejects_small_capacity_or_bad_input);
  RUN_TEST(test_reject_bad_sync);
  RUN_TEST(test_reject_bad_version);
  RUN_TEST(test_reject_bad_length);
  RUN_TEST(test_reject_bad_crc);
  RUN_TEST(test_reject_unknown_type);
  RUN_TEST(test_reject_wrong_dev_id);
  RUN_TEST(test_reject_telemetry_too_short);
  RUN_TEST(test_reject_tlv_overflowing_frame);
  RUN_TEST(test_reject_dangling_tlv_byte);
  RUN_TEST(test_reject_command_plen_mismatch);
  RUN_TEST(test_reject_ack_wrong_length);
  RUN_TEST(test_unknown_tlv_is_skipped);
  RUN_TEST(test_known_tlv_with_unexpected_length_is_ignored);
  RUN_TEST(test_plausible_telemetry);
  RUN_TEST(test_fuzz_decode_never_crashes);
  return UNITY_END();
}
