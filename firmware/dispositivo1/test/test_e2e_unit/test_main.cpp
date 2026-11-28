// Prueba cruzada de punta a punta: el Collar de este proyecto contra la Unit real de
// firmware/dispositivo2, unidos por dos radios simuladas (con perdida de tramas) y con una
// app BLE simulada que escribe comandos y recibe las confirmaciones.
#include <stdlib.h>
#include <string.h>
#include <unity.h>

#include "ble_sim.h"
#include "bytes.h"
#include "collar.h"
#include "radio_sim.h"
#include "unit.h"

using namespace ob;

void setUp(void) {}
void tearDown(void) {}

static const uint16_t kDev = 0x0401;

// ---- El mundo: collar, unidad, app y el "aire" entre las dos radios ----
struct World {
  RadioSim collar_radio;
  RadioSim unit_radio;
  BleSim app;
  Collar* collar;
  Unit* unit;
  GpsReading gps;
  uint8_t battery;
  uint32_t now;
  bool collar_to_unit;  // false = las tramas en ese sentido se pierden
  bool unit_to_collar;
  int loss_pct;         // perdida al azar en los dos sentidos

  World() : collar(nullptr), unit(nullptr), battery(77), now(0), collar_to_unit(true),
            unit_to_collar(true), loss_pct(0) {
    gps.has_position = true;
    gps.is_3d = true;
    gps.lat_e6 = -34603722;
    gps.lon_e6 = -58381592;
    gps.age_ms = 0;
    boot_collar();
    boot_unit(100);
    app.set_connected(true);
  }
  ~World() {
    delete collar;
    delete unit;
  }

  void boot_collar() {
    CollarConfig c;
    c.dev_id = kDev;
    c.fw_major = 1;
    c.fw_minor = 2;
    c.fw_patch = 3;
    c.default_interval_s = 10;
    c.jitter_pct = 10;
    c.ack_delay_ms = 50;
    delete collar;
    collar = new Collar(c, &collar_radio, 0xBEEF);
  }

  void boot_unit(uint8_t first_cmd_id) {
    delete unit;
    unit = new Unit(kDev, &unit_radio, &app, first_cmd_id);
  }

  void carry(RadioSim* from, RadioSim* to, bool up) {
    uint8_t b[kMaxFrameLen];
    size_t n = 0;
    while (from->take_sent(b, sizeof(b), &n)) {
      if (up && rand() % 100 >= loss_pct) to->feed(b, n);
    }
  }

  void run(uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += 10) {
      now += 10;
      collar->tick(now, gps, battery);
      carry(&collar_radio, &unit_radio, collar_to_unit);
      unit->tick(now);
      carry(&unit_radio, &collar_radio, unit_to_collar);
    }
  }

  void app_writes(uint16_t id, uint8_t opcode, uint16_t arg) {
    uint8_t w[kBleCommandLen];
    wr_le16(w, id);
    w[2] = opcode;
    wr_le16(w + 3, arg);
    TEST_ASSERT_TRUE(app.write_command(w, sizeof(w)));
  }

  bool app_gets_ack(uint16_t* id, uint8_t* result) {
    uint8_t b[kBleAckLen];
    if (!app.take_ack(b)) return false;
    *id = rd_le16(b);
    *result = b[2];
    return true;
  }

  BleStatus status() {
    BleStatus s;
    TEST_ASSERT_TRUE(ble_decode_status(app.status_value(), kBleStatusLen, &s));
    return s;
  }

  BleLocation location() {
    BleLocation l;
    TEST_ASSERT_TRUE(ble_decode_location(app.location_value(), kBleLocationLen, &l));
    return l;
  }
};

// ---- Telemetria ----
static void test_unit_shows_the_collar_online_with_its_position(void) {
  World w;
  w.run(1000);
  TEST_ASSERT_TRUE(w.unit->link().online());
  TEST_ASSERT_TRUE(w.unit->link().continuous_listen());
  const BleLocation l = w.location();
  TEST_ASSERT_EQUAL_INT32(-346037220, l.lat_e7);
  TEST_ASSERT_EQUAL_INT32(-583815920, l.lon_e7);
  TEST_ASSERT_EQUAL_UINT8(kBleFix3d, l.fix);
  const BleStatus s = w.status();
  TEST_ASSERT_TRUE(s.collar_online);
  TEST_ASSERT_EQUAL_UINT8(77, s.battery_pct);
  TEST_ASSERT_EQUAL_UINT32(0, w.unit->stats().rx_rejected);
}

static void test_unit_learns_fw_version_from_reboot_frames_without_asking(void) {
  World w;
  w.run(1000);
  uint8_t fw[3] = {0, 0, 0};
  TEST_ASSERT_TRUE(w.unit->link().fw_version(fw));
  TEST_ASSERT_EQUAL_UINT8(1, fw[0]);
  TEST_ASSERT_EQUAL_UINT8(2, fw[1]);
  TEST_ASSERT_EQUAL_UINT8(3, fw[2]);
  TEST_ASSERT_EQUAL_UINT32(0, w.unit->stats().telemetry_requests_sent);
}

static void test_a_minute_of_reports_none_lost_none_rejected(void) {
  World w;
  w.run(60000);
  const LinkStats& s = w.unit->link().stats();
  TEST_ASSERT_TRUE(s.accepted >= 6);
  TEST_ASSERT_EQUAL_UINT32(w.collar->stats().telemetry_sent, s.accepted);
  TEST_ASSERT_EQUAL_UINT32(0, s.invalid);
  TEST_ASSERT_EQUAL_UINT32(0, s.duplicates);
  TEST_ASSERT_EQUAL_UINT32(0, s.lost);
  TEST_ASSERT_EQUAL_UINT32(3, s.reboot_frames);
}

static void test_gps_without_signal_reaches_the_app_as_no_fix_and_aging(void) {
  World w;
  w.run(1000);
  w.gps.age_ms = 40000;
  w.run(12000);
  const BleLocation l = w.location();
  TEST_ASSERT_EQUAL_UINT8(kBleFixNone, l.fix);
  TEST_ASSERT_EQUAL_INT32(0, l.lat_e7);
  TEST_ASSERT_TRUE(w.status().age_s >= 40);
  TEST_ASSERT_TRUE(w.status().collar_online);
}

// ---- Buscar: la variante del grupo ----
static void test_find_me_is_confirmed_to_the_app_and_sounds_ten_seconds(void) {
  World w;
  w.run(1000);
  w.app_writes(1, kBleOpFindMe, 10);
  w.run(300);
  uint16_t id = 0;
  uint8_t result = 0xFF;
  TEST_ASSERT_TRUE(w.app_gets_ack(&id, &result));
  TEST_ASSERT_EQUAL_UINT16(1, id);
  TEST_ASSERT_EQUAL_UINT8(kBleResultOk, result);
  TEST_ASSERT_TRUE(w.collar->find_me().active());
  w.run(9000);
  TEST_ASSERT_TRUE(w.collar->find_me().active());
  w.run(1000);
  TEST_ASSERT_FALSE(w.collar->find_me().active());
  TEST_ASSERT_EQUAL_UINT32(1, w.collar->stats().commands_executed);
}

static void test_find_me_zero_stops_it(void) {
  World w;
  w.run(1000);
  w.app_writes(1, kBleOpFindMe, 60);
  w.run(2000);
  w.app_writes(2, kBleOpFindMe, 0);
  w.run(300);
  TEST_ASSERT_FALSE(w.collar->find_me().active());
  uint16_t id;
  uint8_t result;
  TEST_ASSERT_TRUE(w.app_gets_ack(&id, &result));
  TEST_ASSERT_TRUE(w.app_gets_ack(&id, &result));
  TEST_ASSERT_EQUAL_UINT16(2, id);
  TEST_ASSERT_EQUAL_UINT8(kBleResultOk, result);
}

static void test_lost_commands_are_retried_and_executed_once(void) {
  World w;
  w.run(1000);
  w.unit_to_collar = false;
  w.app_writes(1, kBleOpFindMe, 10);
  w.run(1500);  // se pierden el primer envio y el reintento del segundo 1
  TEST_ASSERT_FALSE(w.collar->find_me().active());
  w.unit_to_collar = true;
  w.run(1000);  // llega el reintento del segundo 2
  uint16_t id;
  uint8_t result;
  TEST_ASSERT_TRUE(w.app_gets_ack(&id, &result));
  TEST_ASSERT_EQUAL_UINT8(kBleResultOk, result);
  TEST_ASSERT_EQUAL_UINT32(1, w.collar->stats().commands_executed);
  TEST_ASSERT_EQUAL_UINT32(0, w.collar->stats().commands_repeated);
}

static void test_lost_acks_are_resent_and_the_alert_does_not_restart(void) {
  World w;
  w.run(1000);
  w.collar_to_unit = false;
  w.app_writes(1, kBleOpFindMe, 10);
  w.run(1500);  // el collar ya suena, pero sus dos ACK se perdieron
  TEST_ASSERT_TRUE(w.collar->find_me().active());
  uint16_t id;
  uint8_t result;
  TEST_ASSERT_FALSE(w.app_gets_ack(&id, &result));
  w.collar_to_unit = true;
  w.run(1000);
  TEST_ASSERT_TRUE(w.app_gets_ack(&id, &result));
  TEST_ASSERT_EQUAL_UINT8(kBleResultOk, result);
  TEST_ASSERT_EQUAL_UINT32(1, w.collar->stats().commands_executed);
  TEST_ASSERT_EQUAL_UINT32(2, w.collar->stats().commands_repeated);
  TEST_ASSERT_TRUE(w.collar->find_me().remaining_s(w.now) <= 8);
}

static void test_unreachable_collar_is_reported_as_no_response(void) {
  World w;
  w.run(1000);
  w.unit_to_collar = false;
  w.app_writes(1, kBleOpFindMe, 10);
  w.run(5000);
  uint16_t id;
  uint8_t result;
  TEST_ASSERT_TRUE(w.app_gets_ack(&id, &result));
  TEST_ASSERT_EQUAL_UINT8(kBleResultNoResponse, result);
  TEST_ASSERT_FALSE(w.collar->find_me().active());
}

// ---- Intervalo de reporte ----
static void test_set_interval_changes_collar_period_and_unit_timeout(void) {
  World w;
  w.run(1000);
  w.app_writes(1, kBleOpSetInterval, 20);
  w.run(300);
  uint16_t id;
  uint8_t result;
  TEST_ASSERT_TRUE(w.app_gets_ack(&id, &result));
  TEST_ASSERT_EQUAL_UINT8(kBleResultOk, result);
  TEST_ASSERT_EQUAL_UINT16(20, w.collar->interval_s());
  TEST_ASSERT_EQUAL_UINT32(70, w.unit->link().offline_timeout_s());

  const uint32_t before = w.collar->stats().telemetry_sent;
  w.run(100000);
  const uint32_t sent = w.collar->stats().telemetry_sent - before;
  TEST_ASSERT_TRUE(sent >= 4 && sent <= 6);
  TEST_ASSERT_TRUE(w.unit->link().online());
}

// ---- Caidas y reinicios ----
static void test_silent_collar_goes_offline_and_comes_back(void) {
  World w;
  w.run(1000);
  w.collar_to_unit = false;
  w.run(61000);
  TEST_ASSERT_FALSE(w.unit->link().online());
  TEST_ASSERT_FALSE(w.status().collar_online);
  w.collar_to_unit = true;
  w.run(12000);
  TEST_ASSERT_TRUE(w.unit->link().online());
  TEST_ASSERT_TRUE(w.status().collar_online);
}

static void test_collar_reboot_is_accepted_by_the_unit(void) {
  World w;
  w.run(45000);
  TEST_ASSERT_TRUE(w.unit->link().last().seq >= 3);
  w.app_writes(1, kBleOpSetInterval, 300);
  w.run(300);
  TEST_ASSERT_EQUAL_UINT32(630, w.unit->link().offline_timeout_s());

  w.boot_collar();
  w.run(1000);
  TEST_ASSERT_EQUAL_UINT16(0, w.unit->link().last().seq);
  TEST_ASSERT_TRUE(w.unit->link().last().reboot());
  TEST_ASSERT_EQUAL_UINT32(0, w.unit->link().stats().duplicates);
  // El collar volvio a su intervalo por defecto y la unidad dejo de asumir los 300 s.
  TEST_ASSERT_EQUAL_UINT16(10, w.collar->interval_s());
  TEST_ASSERT_EQUAL_UINT32(60, w.unit->link().offline_timeout_s());
  w.run(120000);
  TEST_ASSERT_TRUE(w.unit->link().online());
}

static void test_restarted_unit_asks_for_fw_version_and_gets_it(void) {
  World w;
  w.run(45000);  // el collar ya no manda FW_VERSION por su cuenta
  w.boot_unit(7);
  w.run(12000);
  TEST_ASSERT_EQUAL_UINT32(1, w.unit->stats().telemetry_requests_sent);
  TEST_ASSERT_EQUAL_UINT32(1, w.unit->stats().telemetry_requests_acked);
  uint8_t fw[3] = {0, 0, 0};
  TEST_ASSERT_TRUE(w.unit->link().fw_version(fw));
  TEST_ASSERT_EQUAL_UINT8(1, fw[0]);
  TEST_ASSERT_EQUAL_UINT8(2, fw[1]);
  TEST_ASSERT_EQUAL_UINT8(3, fw[2]);
}

static void test_restarted_unit_reusing_a_cmd_id_still_rings_the_collar(void) {
  World w;
  w.run(1000);
  w.app_writes(1, kBleOpFindMe, 3);
  w.run(15000);
  TEST_ASSERT_FALSE(w.collar->find_me().active());
  w.boot_unit(100);  // mismo primer CMD_ID que antes
  w.run(15000);
  w.app_writes(1, kBleOpFindMe, 3);
  w.run(300);
  TEST_ASSERT_TRUE(w.collar->find_me().active());
}

// ---- Enlace malo durante mucho tiempo ----
static void test_soak_with_random_loss(void) {
  srand(2024);
  World w;
  w.run(1000);
  w.loss_pct = 30;
  uint16_t next_id = 1;
  int answered = 0, confirmed = 0;
  for (int round = 0; round < 60; ++round) {
    w.app_writes(next_id, round % 3 == 0 ? kBleOpSetInterval : kBleOpFindMe,
                 round % 3 == 0 ? static_cast<uint16_t>(5 + round) : static_cast<uint16_t>(round % 7));
    w.run(10000);
    uint16_t id = 0;
    uint8_t result = 0xFF;
    TEST_ASSERT_TRUE(w.app_gets_ack(&id, &result));
    TEST_ASSERT_EQUAL_UINT16(next_id, id);
    TEST_ASSERT_TRUE(result == kBleResultOk || result == kBleResultNoResponse);
    TEST_ASSERT_FALSE(w.app_gets_ack(&id, &result));
    ++answered;
    if (result == kBleResultOk) ++confirmed;
    ++next_id;
  }
  TEST_ASSERT_EQUAL_INT(60, answered);
  TEST_ASSERT_TRUE(confirmed >= 40);
  // Lo que el collar transmite nunca es rechazado por la unidad, y nada se ejecuta de mas.
  TEST_ASSERT_EQUAL_UINT32(0, w.unit->stats().rx_rejected);
  TEST_ASSERT_EQUAL_UINT32(0, w.unit->link().stats().invalid);
  TEST_ASSERT_TRUE(w.collar->stats().commands_executed <= 60 + w.unit->stats().telemetry_requests_sent);
  TEST_ASSERT_TRUE(w.collar->find_me().remaining_s(w.now) <= 60);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_unit_shows_the_collar_online_with_its_position);
  RUN_TEST(test_unit_learns_fw_version_from_reboot_frames_without_asking);
  RUN_TEST(test_a_minute_of_reports_none_lost_none_rejected);
  RUN_TEST(test_gps_without_signal_reaches_the_app_as_no_fix_and_aging);
  RUN_TEST(test_find_me_is_confirmed_to_the_app_and_sounds_ten_seconds);
  RUN_TEST(test_find_me_zero_stops_it);
  RUN_TEST(test_lost_commands_are_retried_and_executed_once);
  RUN_TEST(test_lost_acks_are_resent_and_the_alert_does_not_restart);
  RUN_TEST(test_unreachable_collar_is_reported_as_no_response);
  RUN_TEST(test_set_interval_changes_collar_period_and_unit_timeout);
  RUN_TEST(test_silent_collar_goes_offline_and_comes_back);
  RUN_TEST(test_collar_reboot_is_accepted_by_the_unit);
  RUN_TEST(test_restarted_unit_asks_for_fw_version_and_gets_it);
  RUN_TEST(test_restarted_unit_reusing_a_cmd_id_still_rings_the_collar);
  RUN_TEST(test_soak_with_random_loss);
  return UNITY_END();
}
