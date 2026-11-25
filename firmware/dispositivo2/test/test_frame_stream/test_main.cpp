#include <string.h>
#include <unity.h>

#include "../vectors/lora_vectors.h"
#include "frame_codec.h"
#include "frame_stream.h"

using namespace ob;

void setUp(void) {}
void tearDown(void) {}

// Entrega los bytes de a uno y vacia el parser despues de cada push, como hara
// el loop() real. Devuelve cuantas tramas salieron y guarda la ultima.
struct Collected {
  size_t count;
  uint8_t last[kMaxFrameLen];
  size_t last_len;
};

static void feed(FrameStream* s, const uint8_t* data, size_t n, Collected* c) {
  for (size_t i = 0; i < n; ++i) {
    TEST_ASSERT_TRUE(s->push(data[i]));
    uint8_t out[kMaxFrameLen];
    size_t len = 0;
    while (s->next(out, &len)) {
      c->count++;
      memcpy(c->last, out, len);
      c->last_len = len;
    }
  }
}

static void test_single_frame(void) {
  FrameStream s;
  Collected c;
  memset(&c, 0, sizeof(c));
  feed(&s, kVecTelemetryBase, sizeof(kVecTelemetryBase), &c);
  TEST_ASSERT_EQUAL_UINT32(1, c.count);
  TEST_ASSERT_EQUAL_UINT32(sizeof(kVecTelemetryBase), c.last_len);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecTelemetryBase, c.last, sizeof(kVecTelemetryBase));
  TEST_ASSERT_EQUAL_UINT32(0, s.stats().dropped_bytes);
}

static void test_junk_before_and_between_frames(void) {
  FrameStream s;
  Collected c;
  memset(&c, 0, sizeof(c));
  const uint8_t junk[] = {0x00, 0x13, 0x55, 0xFF, 0x7E, 0x55};  // incluye un 0x55 suelto
  feed(&s, junk, sizeof(junk), &c);
  feed(&s, kVecFindMe10, sizeof(kVecFindMe10), &c);
  feed(&s, junk, sizeof(junk), &c);
  feed(&s, kVecAckFindMe, sizeof(kVecAckFindMe), &c);
  TEST_ASSERT_EQUAL_UINT32(2, c.count);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecAckFindMe, c.last, sizeof(kVecAckFindMe));
  TEST_ASSERT_EQUAL_UINT32(2 * sizeof(junk), s.stats().dropped_bytes);
}

static void test_back_to_back_frames(void) {
  FrameStream s;
  Collected c;
  memset(&c, 0, sizeof(c));
  uint8_t burst[sizeof(kVecFindMe10) + sizeof(kVecAckFindMe)];
  memcpy(burst, kVecFindMe10, sizeof(kVecFindMe10));
  memcpy(burst + sizeof(kVecFindMe10), kVecAckFindMe, sizeof(kVecAckFindMe));
  feed(&s, burst, sizeof(burst), &c);
  TEST_ASSERT_EQUAL_UINT32(2, c.count);
}

static void test_corrupted_frame_is_dropped_next_one_recovered(void) {
  FrameStream s;
  Collected c;
  memset(&c, 0, sizeof(c));
  uint8_t bad[sizeof(kVecTelemetryBase)];
  memcpy(bad, kVecTelemetryBase, sizeof(bad));
  bad[12] ^= 0x40;  // CRC invalido
  feed(&s, bad, sizeof(bad), &c);
  TEST_ASSERT_EQUAL_UINT32(0, c.count);
  TEST_ASSERT_TRUE(s.stats().bad_crc >= 1);
  feed(&s, kVecTelemetryNoFix, sizeof(kVecTelemetryNoFix), &c);
  TEST_ASSERT_EQUAL_UINT32(1, c.count);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecTelemetryNoFix, c.last, sizeof(kVecTelemetryNoFix));
}

// Una trama cortada seguida de una buena: el parser debe resincronizarse.
static void test_truncated_frame_then_good_frame(void) {
  FrameStream s;
  Collected c;
  memset(&c, 0, sizeof(c));
  feed(&s, kVecTelemetryBase, 10, &c);  // solo los primeros 10 bytes
  feed(&s, kVecTelemetryBase, sizeof(kVecTelemetryBase), &c);
  TEST_ASSERT_EQUAL_UINT32(1, c.count);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecTelemetryBase, c.last, sizeof(kVecTelemetryBase));
}

// Falso SYNC con LEN=64 que "tapa" una trama valida: al fallar el CRC se
// descarta solo el primer byte y la trama real se recupera.
static void test_false_sync_does_not_hide_valid_frame(void) {
  FrameStream s;
  Collected c;
  memset(&c, 0, sizeof(c));
  const uint8_t fake_header[] = {0xAA, 0x55, 0x01, 0x01, 64};
  uint8_t zeros[64 - sizeof(fake_header) - sizeof(kVecTelemetryBase)];
  memset(zeros, 0, sizeof(zeros));
  feed(&s, fake_header, sizeof(fake_header), &c);
  feed(&s, kVecTelemetryBase, sizeof(kVecTelemetryBase), &c);
  feed(&s, zeros, sizeof(zeros), &c);
  TEST_ASSERT_EQUAL_UINT32(1, c.count);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecTelemetryBase, c.last, sizeof(kVecTelemetryBase));
  TEST_ASSERT_TRUE(s.stats().bad_crc >= 1);
}

static void test_invalid_len_is_counted_and_skipped(void) {
  FrameStream s;
  Collected c;
  memset(&c, 0, sizeof(c));
  const uint8_t bad_len[] = {0xAA, 0x55, 0x01, 0x01, 200, 0x04, 0x01};
  feed(&s, bad_len, sizeof(bad_len), &c);
  feed(&s, kVecFindMe10, sizeof(kVecFindMe10), &c);
  TEST_ASSERT_EQUAL_UINT32(1, c.count);
  TEST_ASSERT_TRUE(s.stats().bad_len >= 1);
}

static uint32_t lcg_state = 987654321;
static uint8_t rnd8(void) {
  lcg_state = lcg_state * 1664525u + 1013904223u;
  return static_cast<uint8_t>(lcg_state >> 24);
}

// Ruido puro: no debe colgarse, desbordar el buffer ni entregar tramas falsas.
static void test_fuzz_random_noise(void) {
  FrameStream s;
  Collected c;
  memset(&c, 0, sizeof(c));
  for (int i = 0; i < 300000; ++i) {
    uint8_t b = rnd8();
    // Aumentamos la frecuencia de AA 55 para estresar la re-sincronizacion.
    if ((i % 7) == 0) b = kSync0;
    if ((i % 7) == 1) b = kSync1;
    feed(&s, &b, 1, &c);
  }
  TEST_ASSERT_EQUAL_UINT32(0, c.count);
}

// Una trama valida enterrada en ruido siempre se recupera.
static void test_valid_frame_survives_noise(void) {
  for (int round = 0; round < 200; ++round) {
    FrameStream s;
    Collected c;
    memset(&c, 0, sizeof(c));
    uint8_t noise[40];
    for (size_t i = 0; i < sizeof(noise); ++i) noise[i] = rnd8();
    feed(&s, noise, sizeof(noise), &c);
    const size_t before = c.count;
    feed(&s, kVecFindMe10, sizeof(kVecFindMe10), &c);
    // Rellenamos con ceros para que cualquier falso encabezado pendiente se resuelva.
    uint8_t pad[kMaxFrameLen];
    memset(pad, 0, sizeof(pad));
    feed(&s, pad, sizeof(pad), &c);
    TEST_ASSERT_EQUAL_UINT32(before + 1, c.count);
  }
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_single_frame);
  RUN_TEST(test_junk_before_and_between_frames);
  RUN_TEST(test_back_to_back_frames);
  RUN_TEST(test_corrupted_frame_is_dropped_next_one_recovered);
  RUN_TEST(test_truncated_frame_then_good_frame);
  RUN_TEST(test_false_sync_does_not_hide_valid_frame);
  RUN_TEST(test_invalid_len_is_counted_and_skipped);
  RUN_TEST(test_fuzz_random_noise);
  RUN_TEST(test_valid_frame_survives_noise);
  return UNITY_END();
}
