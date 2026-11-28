// Collar completo contra una radio de mentira: telemetria periodica, tramas de reinicio,
// estados del GPS, comandos con su ACK, fallas de la radio y una prueba de caos.
#include <stdlib.h>
#include <string.h>
#include <unity.h>

#include "../support/fake_radio.h"
#include "../vectors/lora_vectors.h"
#include "bytes.h"
#include "collar.h"
#include "crc16.h"

using namespace ob;

void setUp(void) {}
void tearDown(void) {}

// ---- Banco de pruebas ----
static CollarConfig config(uint8_t jitter_pct = 0, uint16_t ack_delay_ms = 0) {
  CollarConfig c;
  c.dev_id = LORA_TEST_DEV_ID;
  c.fw_major = 1;
  c.fw_minor = 0;
  c.fw_patch = 0;
  c.default_interval_s = 10;
  c.jitter_pct = jitter_pct;
  c.ack_delay_ms = ack_delay_ms;
  return c;
}

struct Rig {
  FakeRadio radio;
  Collar collar;
  GpsReading gps;
  uint8_t battery;
  uint32_t now;

  explicit Rig(const CollarConfig& c = config(), uint32_t start_ms = 0)
      : collar(c, &radio, 0x1234), battery(100), now(start_ms) {
    gps.has_position = true;
    gps.is_3d = true;
    gps.lat_e6 = -34603722;
    gps.lon_e6 = -58381592;
    gps.age_ms = 0;
  }

  void tick() { collar.tick(now, gps, battery); }

  void run(uint32_t ms, uint32_t step = 10) {
    for (uint32_t t = 0; t < ms; t += step) {
      now += step;
      tick();
    }
  }

  bool take(Frame* f) {
    uint8_t b[kMaxFrameLen];
    size_t n = 0;
    if (!radio.take(b, &n)) return false;
    TEST_ASSERT_EQUAL_INT((int)DecodeStatus::Ok, (int)decode_frame(b, n, LORA_TEST_DEV_ID, f));
    return true;
  }

  // Descarta lo transmitido hasta ahora.
  void flush() { radio.taken = radio.sent_count; }

  void send_command(uint8_t id, uint8_t code, uint8_t plen = 0, uint8_t p0 = 0, uint8_t p1 = 0,
                    uint16_t dev_id = LORA_TEST_DEV_ID) {
    Command c;
    memset(&c, 0, sizeof(c));
    c.cmd_id = id;
    c.cmd_code = code;
    c.plen = plen;
    c.params[0] = p0;
    c.params[1] = p1;
    uint8_t b[kMaxFrameLen];
    const size_t n = encode_command(dev_id, c, b, sizeof(b));
    radio.feed(b, n);
  }
};

// ---- Arranque y tramas de reinicio ----
static void test_first_frame_is_the_official_reboot_vector(void) {
  Rig r;
  r.tick();
  TEST_ASSERT_EQUAL_UINT32(1, r.radio.sent_count);
  TEST_ASSERT_EQUAL_UINT32(sizeof(kVecTelemetryReboot), r.radio.sent_len[0]);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecTelemetryReboot, r.radio.sent[0], sizeof(kVecTelemetryReboot));
}

static void test_first_three_frames_carry_reboot_and_fw_version(void) {
  Rig r;
  r.tick();
  r.run(35000);
  Frame f;
  for (uint16_t i = 0; i < 4; ++i) {
    TEST_ASSERT_TRUE(r.take(&f));
    TEST_ASSERT_EQUAL_UINT16(i, f.telemetry.seq);
    TEST_ASSERT_TRUE(f.telemetry.continuous_listen());
    TEST_ASSERT_FALSE(f.telemetry.power_save());
    if (i < 3) {
      TEST_ASSERT_TRUE(f.telemetry.reboot());
      TEST_ASSERT_TRUE(f.telemetry.has_fw_version);
    } else {
      TEST_ASSERT_FALSE(f.telemetry.reboot());
      TEST_ASSERT_FALSE(f.telemetry.has_fw_version);
    }
  }
}

// ---- Periodo ----
static void test_reports_every_interval(void) {
  Rig r;
  r.tick();
  r.run(9990);
  TEST_ASSERT_EQUAL_UINT32(1, r.radio.sent_count);
  r.run(10);
  TEST_ASSERT_EQUAL_UINT32(2, r.radio.sent_count);
  r.run(10000);
  TEST_ASSERT_EQUAL_UINT32(3, r.radio.sent_count);
}

static void test_jitter_stays_within_ten_percent_and_varies(void) {
  Rig r(config(10));
  r.tick();
  uint32_t last = r.now;
  uint32_t shortest = 0xFFFFFFFFu, longest = 0;
  size_t seen = r.radio.sent_count;
  for (int frames = 0; frames < 30;) {
    r.run(10);
    if (r.radio.sent_count == seen) continue;
    seen = r.radio.sent_count;
    const uint32_t gap = r.now - last;
    last = r.now;
    ++frames;
    TEST_ASSERT_TRUE(gap >= 9000 && gap <= 11000);
    if (gap < shortest) shortest = gap;
    if (gap > longest) longest = gap;
  }
  TEST_ASSERT_TRUE(longest - shortest >= 200);
}

static void test_keeps_reporting_across_millis_wraparound(void) {
  Rig r(config(), 0xFFFFFFFFu - 15000);
  r.tick();
  r.run(30000);
  TEST_ASSERT_EQUAL_UINT32(4, r.radio.sent_count);
}

// ---- GPS y bateria ----
static void test_never_had_position(void) {
  Rig r;
  r.gps.has_position = false;
  r.tick();
  Frame f;
  TEST_ASSERT_TRUE(r.take(&f));
  TEST_ASSERT_EQUAL_UINT8(0, f.telemetry.fix());
  TEST_ASSERT_EQUAL_INT32(0, f.telemetry.lat_e6);
  TEST_ASSERT_EQUAL_INT32(0, f.telemetry.lon_e6);
  TEST_ASSERT_EQUAL_UINT16(kFixAgeNever, f.telemetry.fix_age_s);
}

static void test_lost_signal_reports_no_fix_and_growing_age(void) {
  Rig r;
  r.gps.age_ms = 4999;
  r.tick();
  r.gps.age_ms = 5000;
  r.run(10000);
  r.gps.age_ms = 75000;
  r.run(10000);
  Frame f;
  TEST_ASSERT_TRUE(r.take(&f));
  TEST_ASSERT_EQUAL_UINT8(2, f.telemetry.fix());
  TEST_ASSERT_EQUAL_UINT16(4, f.telemetry.fix_age_s);
  TEST_ASSERT_TRUE(r.take(&f));
  TEST_ASSERT_EQUAL_UINT8(0, f.telemetry.fix());
  TEST_ASSERT_EQUAL_INT32(0, f.telemetry.lat_e6);
  TEST_ASSERT_EQUAL_UINT16(5, f.telemetry.fix_age_s);
  TEST_ASSERT_TRUE(r.take(&f));
  TEST_ASSERT_EQUAL_UINT16(75, f.telemetry.fix_age_s);
}

static void test_fix_age_saturates(void) {
  Rig r;
  r.gps.age_ms = 70000000;
  r.tick();
  Frame f;
  TEST_ASSERT_TRUE(r.take(&f));
  TEST_ASSERT_EQUAL_UINT16(0xFFFF, f.telemetry.fix_age_s);
}

static void test_2d_fix(void) {
  Rig r;
  r.gps.is_3d = false;
  r.tick();
  Frame f;
  TEST_ASSERT_TRUE(r.take(&f));
  TEST_ASSERT_EQUAL_UINT8(1, f.telemetry.fix());
  TEST_ASSERT_EQUAL_INT32(-34603722, f.telemetry.lat_e6);
}

static void test_impossible_coordinates_are_sent_as_no_fix(void) {
  Rig r;
  r.gps.lat_e6 = 91000000;
  r.tick();
  Frame f;
  TEST_ASSERT_TRUE(r.take(&f));
  TEST_ASSERT_EQUAL_UINT8(0, f.telemetry.fix());
  TEST_ASSERT_EQUAL_INT32(0, f.telemetry.lat_e6);
}

static void test_unknown_battery(void) {
  Rig r;
  r.battery = 140;
  r.tick();
  r.battery = 37;
  r.run(10000);
  Frame f;
  TEST_ASSERT_TRUE(r.take(&f));
  TEST_ASSERT_EQUAL_UINT8(kBatteryUnknown, f.telemetry.battery_pct);
  TEST_ASSERT_TRUE(r.take(&f));
  TEST_ASSERT_EQUAL_UINT8(37, f.telemetry.battery_pct);
}

// ---- Comandos ----
static void test_find_me_vector_gets_the_official_ack_and_sounds(void) {
  Rig r;
  r.tick();
  r.flush();
  r.radio.feed(kVecFindMe10, sizeof(kVecFindMe10));
  r.run(10);
  TEST_ASSERT_EQUAL_UINT32(2, r.radio.sent_count);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecAckFindMe, r.radio.sent[1], sizeof(kVecAckFindMe));
  TEST_ASSERT_TRUE(r.collar.find_me().active());

  bool seen_on = false, seen_off = false;
  for (int i = 0; i < 100; ++i) {
    r.run(10);
    if (r.collar.alert_on(r.now)) seen_on = true; else seen_off = true;
  }
  TEST_ASSERT_TRUE(seen_on && seen_off);

  r.run(9000);
  TEST_ASSERT_FALSE(r.collar.find_me().active());
  TEST_ASSERT_FALSE(r.collar.alert_on(r.now));
}

static void test_find_me_zero_vector_stops_the_alert(void) {
  Rig r;
  r.tick();
  r.radio.feed(kVecFindMe10, sizeof(kVecFindMe10));
  r.run(2000);
  r.radio.feed(kVecFindMe0, sizeof(kVecFindMe0));
  r.run(10);
  TEST_ASSERT_FALSE(r.collar.find_me().active());
  TEST_ASSERT_EQUAL_UINT32(2, r.collar.stats().acks_sent);
}

static void test_request_telemetry_answers_ack_then_telemetry_with_fw(void) {
  Rig r;
  r.tick();
  r.run(35000);  // ya pasaron las tramas de reinicio
  r.flush();
  r.radio.feed(kVecRequestTelemetry, sizeof(kVecRequestTelemetry));
  r.run(10);
  Frame f;
  TEST_ASSERT_TRUE(r.take(&f));
  TEST_ASSERT_TRUE(f.type == FrameType::Ack);
  TEST_ASSERT_EQUAL_UINT8(4, f.ack.cmd_id);
  TEST_ASSERT_EQUAL_UINT8(kCmdRequestTelemetry, f.ack.cmd_code);
  TEST_ASSERT_EQUAL_UINT8(kAckOk, f.ack.result);
  TEST_ASSERT_TRUE(r.take(&f));
  TEST_ASSERT_TRUE(f.type == FrameType::Telemetry);
  TEST_ASSERT_TRUE(f.telemetry.has_fw_version);
  TEST_ASSERT_FALSE(f.telemetry.reboot());
  TEST_ASSERT_EQUAL_UINT8(1, f.telemetry.fw_major);

  // La siguiente periodica ya no lleva la version.
  r.run(10000);
  TEST_ASSERT_TRUE(r.take(&f));
  TEST_ASSERT_FALSE(f.telemetry.has_fw_version);
}

static void test_set_interval_vector_changes_the_period(void) {
  Rig r;
  r.tick();
  r.radio.feed(kVecSetInterval15, sizeof(kVecSetInterval15));
  r.run(10);
  TEST_ASSERT_EQUAL_UINT16(15, r.collar.interval_s());
  const size_t before = r.radio.sent_count;
  r.run(14980);
  TEST_ASSERT_EQUAL_UINT32(before, r.radio.sent_count);
  r.run(20);
  TEST_ASSERT_EQUAL_UINT32(before + 1, r.radio.sent_count);
  r.run(15000);
  TEST_ASSERT_EQUAL_UINT32(before + 2, r.radio.sent_count);
}

static void test_invalid_and_unknown_commands_get_their_result(void) {
  Rig r;
  r.tick();
  r.flush();
  r.send_command(1, kCmdFindMe, 1, 61);
  r.run(10);
  r.send_command(2, kCmdSetInterval, 2, 0, 4);
  r.run(10);
  r.send_command(3, 0x70, 1, 9);
  r.run(10);
  Frame f;
  TEST_ASSERT_TRUE(r.take(&f));
  TEST_ASSERT_EQUAL_UINT8(kAckInvalidParam, f.ack.result);
  TEST_ASSERT_TRUE(r.take(&f));
  TEST_ASSERT_EQUAL_UINT8(kAckInvalidParam, f.ack.result);
  TEST_ASSERT_TRUE(r.take(&f));
  TEST_ASSERT_EQUAL_UINT8(kAckUnsupported, f.ack.result);
  TEST_ASSERT_EQUAL_UINT8(0x70, f.ack.cmd_code);
  TEST_ASSERT_FALSE(r.collar.find_me().active());
  TEST_ASSERT_EQUAL_UINT16(10, r.collar.interval_s());
  TEST_ASSERT_EQUAL_UINT32(3, r.collar.stats().commands_rejected);
}

static void test_retransmitted_command_is_acked_again_but_runs_once(void) {
  Rig r;
  r.tick();
  r.flush();
  r.radio.feed(kVecFindMe10, sizeof(kVecFindMe10));
  r.run(1000);
  r.radio.feed(kVecFindMe10, sizeof(kVecFindMe10));
  r.run(1000);
  r.radio.feed(kVecFindMe10, sizeof(kVecFindMe10));
  r.run(10);
  TEST_ASSERT_EQUAL_UINT32(3, r.collar.stats().acks_sent);
  TEST_ASSERT_EQUAL_UINT32(1, r.collar.stats().commands_executed);
  TEST_ASSERT_EQUAL_UINT32(2, r.collar.stats().commands_repeated);
  TEST_ASSERT_EQUAL_UINT8(8, r.collar.find_me().remaining_s(r.now));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecAckFindMe, r.radio.sent[3], sizeof(kVecAckFindMe));
}

static void test_commands_for_another_collar_are_ignored(void) {
  Rig r;
  r.tick();
  r.send_command(9, kCmdFindMe, 1, 10, 0, 0x0402);
  r.send_command(9, kCmdFindMe, 1, 10, 0, 0x0701);
  r.run(10);
  TEST_ASSERT_EQUAL_UINT32(1, r.radio.sent_count);
  TEST_ASSERT_FALSE(r.collar.find_me().active());
  TEST_ASSERT_EQUAL_UINT32(2, r.collar.stats().rx_discarded);
}

static void test_telemetry_and_ack_frames_are_not_commands(void) {
  Rig r;
  r.tick();
  r.radio.feed(kVecTelemetryBase, sizeof(kVecTelemetryBase));
  r.radio.feed(kVecAckFindMe, sizeof(kVecAckFindMe));
  r.run(10);
  TEST_ASSERT_EQUAL_UINT32(1, r.radio.sent_count);
  TEST_ASSERT_EQUAL_UINT32(2, r.collar.stats().rx_discarded);
}

static void test_corrupted_command_is_dropped(void) {
  Rig r;
  r.tick();
  uint8_t b[sizeof(kVecFindMe10)];
  memcpy(b, kVecFindMe10, sizeof(b));
  b[10] = 60;  // sin recalcular el CRC
  r.radio.feed(b, sizeof(b));
  r.run(10);
  TEST_ASSERT_EQUAL_UINT32(1, r.radio.sent_count);
  TEST_ASSERT_FALSE(r.collar.find_me().active());
}

static void test_ack_waits_for_the_configured_delay(void) {
  Rig r(config(0, 50));
  r.tick();
  r.radio.feed(kVecFindMe10, sizeof(kVecFindMe10));
  r.run(40);
  TEST_ASSERT_EQUAL_UINT32(1, r.radio.sent_count);
  TEST_ASSERT_TRUE(r.collar.find_me().active());  // el aviso ya empezo
  r.run(20);
  TEST_ASSERT_EQUAL_UINT32(2, r.radio.sent_count);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecAckFindMe, r.radio.sent[1], sizeof(kVecAckFindMe));
}

static void test_two_commands_in_one_burst_get_both_acks_in_order(void) {
  Rig r(config(0, 50));
  r.tick();
  r.flush();
  r.radio.feed(kVecFindMe10, sizeof(kVecFindMe10));
  r.radio.feed(kVecSetInterval15, sizeof(kVecSetInterval15));
  r.run(100);
  Frame f;
  TEST_ASSERT_TRUE(r.take(&f));
  TEST_ASSERT_EQUAL_UINT8(2, f.ack.cmd_id);
  TEST_ASSERT_TRUE(r.take(&f));
  TEST_ASSERT_EQUAL_UINT8(1, f.ack.cmd_id);
}

// ---- Fallas de la radio ----
static void test_failed_send_keeps_seq_and_recovers_the_radio(void) {
  Rig r;
  r.tick();
  r.radio.send_fails = true;
  r.radio.recover_ok = false;
  r.run(12100);  // la trama de los 10 s falla y se reintenta cada 1 s
  TEST_ASSERT_EQUAL_UINT16(1, r.collar.next_seq());
  TEST_ASSERT_EQUAL_UINT32(3, r.collar.stats().tx_failed);
  TEST_ASSERT_EQUAL_UINT32(1, r.radio.recover_calls);

  r.run(5000);  // la recuperacion se reintenta espaciada, no en cada vuelta
  TEST_ASSERT_EQUAL_UINT32(2, r.radio.recover_calls);

  r.radio.recover_ok = true;
  r.run(6000);
  TEST_ASSERT_FALSE(r.radio.send_fails);
  Frame f;
  r.radio.taken = r.radio.sent_count - 1;
  TEST_ASSERT_TRUE(r.take(&f));
  TEST_ASSERT_TRUE(f.telemetry.seq >= 1);
  TEST_ASSERT_TRUE(f.telemetry.reboot());  // las tramas de reinicio no se gastaron en los fallos
}

// ---- Caos: con cualquier entrada, todo lo que sale es una trama valida ----
static void test_chaos_everything_sent_is_valid(void) {
  srand(12345);
  Rig r(config(10, 20));
  size_t checked = 0;
  for (int step = 0; step < 60000; ++step) {
    r.now += 10;
    const int dice = rand() % 100;
    if (dice < 20) {
      uint8_t junk[24];
      const size_t n = 1 + rand() % sizeof(junk);
      for (size_t i = 0; i < n; ++i) junk[i] = static_cast<uint8_t>(rand());
      if (rand() % 4 == 0) { junk[0] = 0xAA; junk[1 % n] = 0x55; }
      r.radio.feed(junk, n);
    } else if (dice < 25) {
      r.send_command(static_cast<uint8_t>(rand()), static_cast<uint8_t>(rand() % 6),
                     static_cast<uint8_t>(rand() % 4), static_cast<uint8_t>(rand()),
                     static_cast<uint8_t>(rand()));
    }
    r.gps.has_position = rand() % 10 != 0;
    r.gps.age_ms = static_cast<uint32_t>(rand()) * 3;
    r.gps.lat_e6 = (rand() % 2000 - 1000) * 100000;
    r.gps.lon_e6 = (rand() % 4000 - 2000) * 100000;
    r.battery = static_cast<uint8_t>(rand());
    r.radio.send_fails = rand() % 50 == 0;
    r.tick();

    uint8_t b[kMaxFrameLen];
    size_t n = 0;
    while (r.radio.take(b, &n)) {
      Frame f;
      TEST_ASSERT_EQUAL_INT((int)DecodeStatus::Ok, (int)decode_frame(b, n, LORA_TEST_DEV_ID, &f));
      TEST_ASSERT_TRUE(f.type == FrameType::Telemetry || f.type == FrameType::Ack);
      if (f.type == FrameType::Telemetry) {
        TEST_ASSERT_TRUE(telemetry_is_plausible(f.telemetry));
        TEST_ASSERT_TRUE(f.telemetry.continuous_listen());
      } else {
        TEST_ASSERT_TRUE(f.ack.result <= kAckFailed);
      }
      ++checked;
    }
    r.radio.sent_count = r.radio.taken = 0;
    TEST_ASSERT_TRUE(r.collar.find_me().remaining_s(r.now) <= kFindMeMaxS);
  }
  TEST_ASSERT_TRUE(checked > 100);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_first_frame_is_the_official_reboot_vector);
  RUN_TEST(test_first_three_frames_carry_reboot_and_fw_version);
  RUN_TEST(test_reports_every_interval);
  RUN_TEST(test_jitter_stays_within_ten_percent_and_varies);
  RUN_TEST(test_keeps_reporting_across_millis_wraparound);
  RUN_TEST(test_never_had_position);
  RUN_TEST(test_lost_signal_reports_no_fix_and_growing_age);
  RUN_TEST(test_fix_age_saturates);
  RUN_TEST(test_2d_fix);
  RUN_TEST(test_impossible_coordinates_are_sent_as_no_fix);
  RUN_TEST(test_unknown_battery);
  RUN_TEST(test_find_me_vector_gets_the_official_ack_and_sounds);
  RUN_TEST(test_find_me_zero_vector_stops_the_alert);
  RUN_TEST(test_request_telemetry_answers_ack_then_telemetry_with_fw);
  RUN_TEST(test_set_interval_vector_changes_the_period);
  RUN_TEST(test_invalid_and_unknown_commands_get_their_result);
  RUN_TEST(test_retransmitted_command_is_acked_again_but_runs_once);
  RUN_TEST(test_commands_for_another_collar_are_ignored);
  RUN_TEST(test_telemetry_and_ack_frames_are_not_commands);
  RUN_TEST(test_corrupted_command_is_dropped);
  RUN_TEST(test_ack_waits_for_the_configured_delay);
  RUN_TEST(test_two_commands_in_one_burst_get_both_acks_in_order);
  RUN_TEST(test_failed_send_keeps_seq_and_recovers_the_radio);
  RUN_TEST(test_chaos_everything_sent_is_valid);
  return UNITY_END();
}
