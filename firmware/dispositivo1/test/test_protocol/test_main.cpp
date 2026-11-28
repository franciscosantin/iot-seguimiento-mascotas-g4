// Protocolo desde el lado del collar: CRC, los 8 vectores oficiales (leer y volver a
// escribir los mismos bytes), un caso por cada paso de validacion y el parser de flujo.
#include <string.h>
#include <unity.h>

#include "../vectors/lora_vectors.h"
#include "bytes.h"
#include "crc16.h"
#include "frame_codec.h"
#include "frame_stream.h"

using namespace ob;

void setUp(void) {}
void tearDown(void) {}

static void reseal(uint8_t* b, size_t n) { wr_be16(b + n - 2, crc16_ccitt_false(b + 2, n - 4)); }

// ---- CRC ----
static void test_crc_reference_vector(void) {
  TEST_ASSERT_EQUAL_HEX16(0x29B1, crc16_ccitt_false((const uint8_t*)"123456789", 9));
}

// ---- Vectores oficiales ----
static void roundtrip(const uint8_t* vec, size_t n) {
  Frame f;
  TEST_ASSERT_EQUAL_INT((int)DecodeStatus::Ok, (int)decode_frame(vec, n, LORA_TEST_DEV_ID, &f));
  uint8_t out[kMaxFrameLen];
  size_t m = 0;
  if (f.type == FrameType::Telemetry) m = encode_telemetry(f.dev_id, f.telemetry, out, sizeof(out));
  if (f.type == FrameType::Command) m = encode_command(f.dev_id, f.command, out, sizeof(out));
  if (f.type == FrameType::Ack) m = encode_ack(f.dev_id, f.ack, out, sizeof(out));
  TEST_ASSERT_EQUAL_UINT32(n, m);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(vec, out, n);
}

static void test_all_official_vectors_roundtrip(void) {
  roundtrip(kVecTelemetryBase, sizeof(kVecTelemetryBase));
  roundtrip(kVecTelemetryNoFix, sizeof(kVecTelemetryNoFix));
  roundtrip(kVecTelemetryReboot, sizeof(kVecTelemetryReboot));
  roundtrip(kVecSetInterval15, sizeof(kVecSetInterval15));
  roundtrip(kVecFindMe10, sizeof(kVecFindMe10));
  roundtrip(kVecFindMe0, sizeof(kVecFindMe0));
  roundtrip(kVecRequestTelemetry, sizeof(kVecRequestTelemetry));
  roundtrip(kVecAckFindMe, sizeof(kVecAckFindMe));
}

static void test_telemetry_base_fields(void) {
  Frame f;
  decode_frame(kVecTelemetryBase, sizeof(kVecTelemetryBase), LORA_TEST_DEV_ID, &f);
  TEST_ASSERT_EQUAL_UINT16(1, f.telemetry.seq);
  TEST_ASSERT_EQUAL_UINT8(2, f.telemetry.fix());
  TEST_ASSERT_TRUE(f.telemetry.continuous_listen());
  TEST_ASSERT_FALSE(f.telemetry.reboot());
  TEST_ASSERT_EQUAL_INT32(-34603722, f.telemetry.lat_e6);
  TEST_ASSERT_EQUAL_INT32(-58381592, f.telemetry.lon_e6);
  TEST_ASSERT_EQUAL_UINT8(85, f.telemetry.battery_pct);
  TEST_ASSERT_EQUAL_UINT16(2, f.telemetry.fix_age_s);
  TEST_ASSERT_FALSE(f.telemetry.has_fw_version);
}

static void test_reboot_vector_carries_fw_version(void) {
  Frame f;
  decode_frame(kVecTelemetryReboot, sizeof(kVecTelemetryReboot), LORA_TEST_DEV_ID, &f);
  TEST_ASSERT_TRUE(f.telemetry.reboot());
  TEST_ASSERT_TRUE(f.telemetry.has_fw_version);
  TEST_ASSERT_EQUAL_UINT8(1, f.telemetry.fw_major);
  TEST_ASSERT_EQUAL_UINT8(0, f.telemetry.fw_minor);
}

static void test_command_vectors_fields(void) {
  Frame f;
  decode_frame(kVecSetInterval15, sizeof(kVecSetInterval15), LORA_TEST_DEV_ID, &f);
  TEST_ASSERT_EQUAL_UINT8(1, f.command.cmd_id);
  TEST_ASSERT_EQUAL_UINT8(kCmdSetInterval, f.command.cmd_code);
  TEST_ASSERT_EQUAL_UINT8(2, f.command.plen);
  TEST_ASSERT_EQUAL_UINT16(15, rd_be16(f.command.params));

  decode_frame(kVecFindMe10, sizeof(kVecFindMe10), LORA_TEST_DEV_ID, &f);
  TEST_ASSERT_EQUAL_UINT8(2, f.command.cmd_id);
  TEST_ASSERT_EQUAL_UINT8(kCmdFindMe, f.command.cmd_code);
  TEST_ASSERT_EQUAL_UINT8(10, f.command.params[0]);

  decode_frame(kVecRequestTelemetry, sizeof(kVecRequestTelemetry), LORA_TEST_DEV_ID, &f);
  TEST_ASSERT_EQUAL_UINT8(4, f.command.cmd_id);
  TEST_ASSERT_EQUAL_UINT8(kCmdRequestTelemetry, f.command.cmd_code);
  TEST_ASSERT_EQUAL_UINT8(0, f.command.plen);
}

// ---- Un caso negativo por cada paso de validacion ----
static DecodeStatus decode_mutated(size_t offset, uint8_t value, bool fix_crc) {
  uint8_t b[sizeof(kVecFindMe10)];
  memcpy(b, kVecFindMe10, sizeof(b));
  b[offset] = value;
  if (fix_crc) reseal(b, sizeof(b));
  Frame f;
  return decode_frame(b, sizeof(b), LORA_TEST_DEV_ID, &f);
}

static void test_validation_steps_in_order(void) {
  TEST_ASSERT_EQUAL_INT((int)DecodeStatus::BadSync, (int)decode_mutated(1, 0x54, true));
  TEST_ASSERT_EQUAL_INT((int)DecodeStatus::BadVersion, (int)decode_mutated(2, 0x02, true));
  TEST_ASSERT_EQUAL_INT((int)DecodeStatus::BadLength, (int)decode_mutated(4, 0x0E, true));
  TEST_ASSERT_EQUAL_INT((int)DecodeStatus::BadCrc, (int)decode_mutated(10, 0x0B, false));
  TEST_ASSERT_EQUAL_INT((int)DecodeStatus::UnknownType, (int)decode_mutated(3, 0x07, true));
  TEST_ASSERT_EQUAL_INT((int)DecodeStatus::WrongDevId, (int)decode_mutated(6, 0x02, true));
  TEST_ASSERT_EQUAL_INT((int)DecodeStatus::Malformed, (int)decode_mutated(9, 0x05, true));
}

static void test_other_group_frame_is_rejected(void) {
  Frame f;
  TEST_ASSERT_EQUAL_INT((int)DecodeStatus::WrongDevId,
                        (int)decode_frame(kVecFindMe10, sizeof(kVecFindMe10), 0x0701, &f));
}

static void test_truncated_tlv_is_malformed(void) {
  uint8_t b[sizeof(kVecTelemetryReboot)];
  memcpy(b, kVecTelemetryReboot, sizeof(b));
  b[22] = 9;  // el TLV dice ocupar mas de lo que queda en la trama
  reseal(b, sizeof(b));
  Frame f;
  TEST_ASSERT_EQUAL_INT((int)DecodeStatus::Malformed,
                        (int)decode_frame(b, sizeof(b), LORA_TEST_DEV_ID, &f));
}

// ---- Al enviar no se produce nada que la unidad vaya a descartar ----
static Telemetry valid_telemetry(void) {
  Frame f;
  decode_frame(kVecTelemetryBase, sizeof(kVecTelemetryBase), LORA_TEST_DEV_ID, &f);
  return f.telemetry;
}

static void test_encoder_refuses_invalid_telemetry(void) {
  uint8_t out[kMaxFrameLen];
  Telemetry t = valid_telemetry();
  t.flags = 0x03 | kFlagContinuousListen;
  TEST_ASSERT_EQUAL_UINT32(0, encode_telemetry(LORA_TEST_DEV_ID, t, out, sizeof(out)));

  t = valid_telemetry();
  t.flags |= 0x20;
  TEST_ASSERT_EQUAL_UINT32(0, encode_telemetry(LORA_TEST_DEV_ID, t, out, sizeof(out)));

  t = valid_telemetry();
  t.flags |= kFlagReboot;
  TEST_ASSERT_EQUAL_UINT32(0, encode_telemetry(LORA_TEST_DEV_ID, t, out, sizeof(out)));

  t = valid_telemetry();
  t.battery_pct = 101;
  TEST_ASSERT_EQUAL_UINT32(0, encode_telemetry(LORA_TEST_DEV_ID, t, out, sizeof(out)));

  t = valid_telemetry();
  t.flags = kFlagContinuousListen;
  TEST_ASSERT_EQUAL_UINT32(0, encode_telemetry(LORA_TEST_DEV_ID, t, out, sizeof(out)));

  t = valid_telemetry();
  t.lat_e6 = 90000001;
  TEST_ASSERT_EQUAL_UINT32(0, encode_telemetry(LORA_TEST_DEV_ID, t, out, sizeof(out)));
}

static void test_encoder_refuses_unknown_ack_result(void) {
  uint8_t out[kMaxFrameLen];
  const Ack a = {1, kCmdFindMe, 4};
  TEST_ASSERT_EQUAL_UINT32(0, encode_ack(LORA_TEST_DEV_ID, a, out, sizeof(out)));
}

// ---- Parser de flujo (RadioSim por puerto serie) ----
static size_t push_all(FrameStream* s, const uint8_t* data, size_t n, uint8_t* last, size_t* last_len) {
  size_t frames = 0;
  for (size_t i = 0; i < n; ++i) {
    s->push(data[i]);
    while (s->next(last, last_len)) ++frames;
  }
  return frames;
}

static void test_stream_finds_frame_after_garbage(void) {
  FrameStream s;
  uint8_t in[80];
  const uint8_t noise[] = {0x00, 0xAA, 0x13, 0xAA, 0x55, 0x01, 0x02, 0x99, 0x55};
  memcpy(in, noise, sizeof(noise));
  memcpy(in + sizeof(noise), kVecFindMe10, sizeof(kVecFindMe10));
  uint8_t out[kMaxFrameLen];
  size_t n = 0;
  TEST_ASSERT_EQUAL_UINT32(1, push_all(&s, in, sizeof(noise) + sizeof(kVecFindMe10), out, &n));
  TEST_ASSERT_EQUAL_UINT32(sizeof(kVecFindMe10), n);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecFindMe10, out, n);
}

static void test_stream_bad_crc_drops_one_byte_only(void) {
  // Un falso encabezado con LEN 12 justo antes de una trama valida no debe esconderla.
  FrameStream s;
  uint8_t in[64];
  const uint8_t fake[] = {0xAA, 0x55, 0x01, 0x02, 0x0C};
  memcpy(in, fake, sizeof(fake));
  memcpy(in + sizeof(fake), kVecAckFindMe, sizeof(kVecAckFindMe));
  uint8_t out[kMaxFrameLen];
  size_t n = 0;
  TEST_ASSERT_EQUAL_UINT32(1, push_all(&s, in, sizeof(fake) + sizeof(kVecAckFindMe), out, &n));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecAckFindMe, out, n);
  TEST_ASSERT_TRUE(s.stats().bad_crc >= 1);
}

static void test_stream_two_frames_back_to_back(void) {
  FrameStream s;
  uint8_t in[64];
  memcpy(in, kVecFindMe10, sizeof(kVecFindMe10));
  memcpy(in + sizeof(kVecFindMe10), kVecRequestTelemetry, sizeof(kVecRequestTelemetry));
  uint8_t out[kMaxFrameLen];
  size_t n = 0;
  TEST_ASSERT_EQUAL_UINT32(
      2, push_all(&s, in, sizeof(kVecFindMe10) + sizeof(kVecRequestTelemetry), out, &n));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecRequestTelemetry, out, n);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_crc_reference_vector);
  RUN_TEST(test_all_official_vectors_roundtrip);
  RUN_TEST(test_telemetry_base_fields);
  RUN_TEST(test_reboot_vector_carries_fw_version);
  RUN_TEST(test_command_vectors_fields);
  RUN_TEST(test_validation_steps_in_order);
  RUN_TEST(test_other_group_frame_is_rejected);
  RUN_TEST(test_truncated_tlv_is_malformed);
  RUN_TEST(test_encoder_refuses_invalid_telemetry);
  RUN_TEST(test_encoder_refuses_unknown_ack_result);
  RUN_TEST(test_stream_finds_frame_after_garbage);
  RUN_TEST(test_stream_bad_crc_drops_one_byte_only);
  RUN_TEST(test_stream_two_frames_back_to_back);
  return UNITY_END();
}
