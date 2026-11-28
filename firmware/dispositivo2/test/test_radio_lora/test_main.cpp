// Pruebas de RadioLoRa (logica de la radio real) con un chip falso.
#include <string.h>
#include <unity.h>

#include "ble_sim.h"
#include "fake_lora_chip.h"
#include "radio_lora.h"
#include "raw_frame.h"
#include "supervisor.h"
#include "unit.h"

using namespace ob;

void setUp(void) {}
void tearDown(void) {}

static uint32_t g_now = 0;
static uint32_t fake_clock() { return g_now; }

struct Rig {
  FakeLoRaChip chip;
  RadioLoRa radio;
  Rig() : radio(&chip, fake_clock) { g_now = 1000; }
};

static size_t read_all(RadioLoRa& r, uint8_t* out, size_t cap, RxInfo* info = nullptr) {
  return r.read(out, cap, info);
}

// =====================================================================
// 1. Arranque
// =====================================================================
static void test_begin_configures_and_starts_listening(void) {
  Rig r;
  TEST_ASSERT_TRUE(r.radio.begin());
  TEST_ASSERT_EQUAL_UINT32(1, r.chip.configure_calls);
  TEST_ASSERT_EQUAL_UINT32(1, r.chip.start_receive_calls);
  TEST_ASSERT_FALSE(r.radio.failed());
  TEST_ASSERT_TRUE(r.radio.healthy());
}

static void test_begin_failure_leaves_the_radio_failed_and_inert(void) {
  Rig r;
  r.chip.configure_ok = false;
  TEST_ASSERT_FALSE(r.radio.begin());
  TEST_ASSERT_TRUE(r.radio.failed());
  TEST_ASSERT_FALSE(r.radio.healthy());
  uint8_t b[64];
  TEST_ASSERT_EQUAL_UINT32(0, read_all(r.radio, b, sizeof(b)));
  const uint8_t f[12] = {0xAA, 0x55};
  TEST_ASSERT_FALSE(r.radio.send(f, sizeof(f)));
  TEST_ASSERT_EQUAL_UINT32(0, r.chip.tx_count);
}

static void test_used_before_begin_is_safe(void) {
  Rig r;                                   // nunca se llamo a begin()
  uint8_t b[64];
  TEST_ASSERT_EQUAL_UINT32(0, read_all(r.radio, b, sizeof(b)));
  const uint8_t f[12] = {0xAA, 0x55};
  TEST_ASSERT_FALSE(r.radio.send(f, sizeof(f)));
  TEST_ASSERT_FALSE(r.radio.healthy());
}

// =====================================================================
// 2. Recepcion
// =====================================================================
static void test_received_packet_is_delivered_with_its_link_quality(void) {
  Rig r;
  r.radio.begin();
  const uint8_t pkt[5] = {1, 2, 3, 4, 5};
  r.chip.arrive(pkt, sizeof(pkt), -101, 3);
  uint8_t b[64];
  RxInfo info = {0, 0};
  TEST_ASSERT_EQUAL_UINT32(5, read_all(r.radio, b, sizeof(b), &info));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(pkt, b, 5);
  TEST_ASSERT_EQUAL_INT(-101, info.rssi_dbm);
  TEST_ASSERT_EQUAL_INT(3, info.snr_db);
  TEST_ASSERT_EQUAL_UINT32(2, r.chip.start_receive_calls);   // se volvio a armar la recepcion
  TEST_ASSERT_EQUAL_UINT32(0, read_all(r.radio, b, sizeof(b)));  // nada mas
}

static void test_packets_are_fifo_and_each_keeps_its_own_quality(void) {
  Rig r;
  r.radio.begin();
  uint8_t b[64];
  RxInfo info;
  const uint8_t p1[3] = {1, 1, 1}, p2[2] = {2, 2};
  r.chip.arrive(p1, 3, -80, 5);
  // se leen de a uno: el chip solo guarda un paquete a la vez, la cola guarda los ya leidos
  r.radio.read(b, 0, nullptr);            // cap 0: solo atiende el chip, no entrega
  r.chip.arrive(p2, 2, -95, 1);
  r.radio.read(b, 0, nullptr);
  TEST_ASSERT_EQUAL_UINT32(3, read_all(r.radio, b, sizeof(b), &info));
  TEST_ASSERT_EQUAL_UINT8(1, b[0]);
  TEST_ASSERT_EQUAL_INT(-80, info.rssi_dbm);
  TEST_ASSERT_EQUAL_UINT32(2, read_all(r.radio, b, sizeof(b), &info));
  TEST_ASSERT_EQUAL_UINT8(2, b[0]);
  TEST_ASSERT_EQUAL_INT(-95, info.rssi_dbm);
}

static void test_read_with_a_small_buffer_delivers_in_pieces_without_losing_bytes(void) {
  Rig r;
  r.radio.begin();
  const uint8_t pkt[10] = {10, 11, 12, 13, 14, 15, 16, 17, 18, 19};
  r.chip.arrive(pkt, sizeof(pkt));
  uint8_t b[4];
  uint8_t all[10];
  size_t got = 0, n;
  while ((n = read_all(r.radio, b, sizeof(b))) > 0) {
    memcpy(all + got, b, n);
    got += n;
  }
  TEST_ASSERT_EQUAL_UINT32(10, got);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(pkt, all, 10);
}

static void test_bad_physical_crc_is_dropped_and_counted_and_listening_continues(void) {
  Rig r;
  r.radio.begin();
  const uint8_t pkt[4] = {9, 9, 9, 9};
  r.chip.arrive(pkt, 4, -90, 7, true);
  uint8_t b[64];
  TEST_ASSERT_EQUAL_UINT32(0, read_all(r.radio, b, sizeof(b)));
  TEST_ASSERT_EQUAL_UINT32(1, r.radio.stats().rx_invalid);
  TEST_ASSERT_EQUAL_UINT32(2, r.chip.start_receive_calls);
  TEST_ASSERT_FALSE(r.radio.failed());
}

static void test_oversize_packet_is_dropped_and_counted(void) {
  Rig r;
  r.radio.begin();
  uint8_t big[kMaxFrameLen + 1];
  memset(big, 0xAB, sizeof(big));
  r.chip.arrive(big, sizeof(big));
  uint8_t b[64];
  TEST_ASSERT_EQUAL_UINT32(0, read_all(r.radio, b, sizeof(b)));
  TEST_ASSERT_EQUAL_UINT32(1, r.radio.stats().rx_oversize);
  uint8_t exact[kMaxFrameLen];
  memset(exact, 0xCD, sizeof(exact));
  r.chip.arrive(exact, sizeof(exact));                            // 64 B es el maximo valido
  TEST_ASSERT_EQUAL_UINT32(kMaxFrameLen, read_all(r.radio, b, sizeof(b)));
}

static void test_queue_overflow_loses_the_newest_and_counts_it(void) {
  Rig r;
  r.radio.begin();
  uint8_t b[64];
  for (uint8_t i = 0; i < kLoRaRxQueueSlots + 3; ++i) {
    const uint8_t pkt[2] = {i, i};
    r.chip.arrive(pkt, 2);
    r.radio.read(b, 0, nullptr);          // atiende el chip sin entregar: la cola se llena
  }
  TEST_ASSERT_EQUAL_UINT32(3, r.radio.stats().rx_overflow);
  for (uint8_t i = 0; i < kLoRaRxQueueSlots; ++i) {               // los primeros siguen intactos y en orden
    TEST_ASSERT_EQUAL_UINT32(2, read_all(r.radio, b, sizeof(b)));
    TEST_ASSERT_EQUAL_UINT8(i, b[0]);
  }
  TEST_ASSERT_EQUAL_UINT32(0, read_all(r.radio, b, sizeof(b)));
}

static void test_chip_failing_to_rearm_reception_marks_the_radio_failed(void) {
  Rig r;
  r.radio.begin();
  r.chip.start_receive_ok = false;
  const uint8_t pkt[2] = {1, 2};
  r.chip.arrive(pkt, 2);
  uint8_t b[64];
  TEST_ASSERT_EQUAL_UINT32(2, read_all(r.radio, b, sizeof(b)));  // el paquete ya leido no se pierde
  TEST_ASSERT_TRUE(r.radio.failed());
  TEST_ASSERT_FALSE(r.radio.healthy());                           // el Supervisor se entera
  r.chip.start_receive_ok = true;
  TEST_ASSERT_TRUE(r.radio.recover());
  TEST_ASSERT_TRUE(r.radio.healthy());
}

// =====================================================================
// 3. Transmision (half-duplex)
// =====================================================================
static void test_send_transmits_without_blocking_and_is_busy_until_done(void) {
  Rig r;
  r.radio.begin();
  const uint8_t f[12] = {0xAA, 0x55, 1, 2, 12};
  TEST_ASSERT_TRUE(r.radio.send(f, sizeof(f)));
  TEST_ASSERT_TRUE(r.radio.transmitting());
  TEST_ASSERT_EQUAL_UINT32(12, r.chip.tx_len);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(f, r.chip.tx, 12);
  TEST_ASSERT_FALSE(r.radio.send(f, sizeof(f)));                  // ocupada: no hay cola oculta
  TEST_ASSERT_EQUAL_UINT32(1, r.radio.stats().tx_busy);
  TEST_ASSERT_EQUAL_UINT32(1, r.chip.tx_count);

  r.chip.finish_transmission();
  uint8_t b[64];
  read_all(r.radio, b, sizeof(b));                                // el loop atiende el chip
  TEST_ASSERT_FALSE(r.radio.transmitting());
  TEST_ASSERT_EQUAL_UINT32(2, r.chip.start_receive_calls);        // vuelve a escuchar
  TEST_ASSERT_TRUE(r.radio.send(f, sizeof(f)));                   // y ya puede transmitir otra
}

static void test_send_rejects_invalid_sizes(void) {
  Rig r;
  r.radio.begin();
  uint8_t big[kMaxFrameLen + 1] = {0};
  TEST_ASSERT_FALSE(r.radio.send(big, 0));
  TEST_ASSERT_FALSE(r.radio.send(big, kMaxFrameLen + 1));
  TEST_ASSERT_FALSE(r.radio.send(nullptr, 5));
  TEST_ASSERT_TRUE(r.radio.send(big, kMaxFrameLen));
  TEST_ASSERT_EQUAL_UINT32(1, r.chip.tx_count);
}

static void test_a_packet_that_already_arrived_survives_the_switch_to_transmit(void) {
  Rig r;
  r.radio.begin();
  const uint8_t pkt[3] = {7, 8, 9};
  r.chip.arrive(pkt, 3);                                          // llego pero nadie lo leyo todavia
  const uint8_t f[12] = {0xAA, 0x55};
  TEST_ASSERT_TRUE(r.radio.send(f, sizeof(f)));                   // send() atiende el chip antes
  uint8_t b[64];
  TEST_ASSERT_EQUAL_UINT32(3, read_all(r.radio, b, sizeof(b)));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(pkt, b, 3);
}

static void test_transmit_that_never_finishes_times_out_and_the_radio_listens_again(void) {
  Rig r;
  r.radio.begin();
  const uint8_t f[12] = {0xAA, 0x55};
  r.radio.send(f, sizeof(f));
  uint8_t b[64];
  g_now += kLoRaTxTimeoutMs - 1;
  read_all(r.radio, b, sizeof(b));
  TEST_ASSERT_TRUE(r.radio.transmitting());                       // todavia dentro del plazo
  g_now += 1;
  read_all(r.radio, b, sizeof(b));
  TEST_ASSERT_FALSE(r.radio.transmitting());
  TEST_ASSERT_EQUAL_UINT32(1, r.radio.stats().tx_timeouts);
  TEST_ASSERT_TRUE(r.radio.send(f, sizeof(f)));                   // no queda trabada
}

static void test_tx_timeout_survives_clock_wraparound(void) {
  Rig r;
  r.radio.begin();
  g_now = 0xFFFFFFF0u;
  const uint8_t f[12] = {0xAA, 0x55};
  r.radio.send(f, sizeof(f));
  g_now = 0x00000010u + 100;                                      // 116 ms despues, el reloj dio la vuelta
  uint8_t b[64];
  read_all(r.radio, b, sizeof(b));
  TEST_ASSERT_TRUE(r.radio.transmitting());                       // no es timeout
  g_now = 0xFFFFFFF0u + kLoRaTxTimeoutMs;
  read_all(r.radio, b, sizeof(b));
  TEST_ASSERT_FALSE(r.radio.transmitting());
}

static void test_chip_refusing_to_transmit_fails_the_send_and_keeps_listening(void) {
  Rig r;
  r.radio.begin();
  r.chip.start_transmit_ok = false;
  const uint8_t f[12] = {0xAA, 0x55};
  TEST_ASSERT_FALSE(r.radio.send(f, sizeof(f)));
  TEST_ASSERT_FALSE(r.radio.transmitting());
  TEST_ASSERT_EQUAL_UINT32(1, r.radio.stats().chip_failures);
  TEST_ASSERT_EQUAL_UINT32(2, r.chip.start_receive_calls);        // quedo escuchando
  TEST_ASSERT_FALSE(r.radio.failed());
}

static void test_nothing_is_received_while_transmitting(void) {
  Rig r;
  r.radio.begin();
  const uint8_t f[12] = {0xAA, 0x55};
  r.radio.send(f, sizeof(f));
  const uint8_t pkt[2] = {1, 2};
  r.chip.arrive(pkt, 2);                                          // el chip falso no entrega durante TX
  uint8_t b[64];
  TEST_ASSERT_EQUAL_UINT32(0, read_all(r.radio, b, sizeof(b)));
}

// =====================================================================
// 4. Autodiagnostico y recuperacion
// =====================================================================
static void test_failed_selftest_makes_it_unhealthy_and_recover_reconfigures(void) {
  Rig r;
  r.radio.begin();
  r.chip.selftest_ok = false;
  TEST_ASSERT_FALSE(r.radio.healthy());
  r.chip.selftest_ok = true;
  const uint32_t before = r.chip.configure_calls;
  TEST_ASSERT_TRUE(r.radio.recover());
  TEST_ASSERT_EQUAL_UINT32(before + 1, r.chip.configure_calls);
  TEST_ASSERT_TRUE(r.radio.healthy());
}

static void test_recover_discards_stale_packets_and_a_stuck_transmission(void) {
  Rig r;
  r.radio.begin();
  const uint8_t f[12] = {0xAA, 0x55};
  r.radio.send(f, sizeof(f));                                     // transmision colgada
  TEST_ASSERT_TRUE(r.radio.recover());
  TEST_ASSERT_FALSE(r.radio.transmitting());
  TEST_ASSERT_TRUE(r.radio.send(f, sizeof(f)));                   // vuelve a funcionar
}

static void test_failed_recover_keeps_it_failed(void) {
  Rig r;
  r.radio.begin();
  r.chip.configure_ok = false;
  TEST_ASSERT_FALSE(r.radio.recover());
  TEST_ASSERT_TRUE(r.radio.failed());
  TEST_ASSERT_FALSE(r.radio.healthy());
}

// =====================================================================
// 5. Integrado con la unidad y el supervisor
// =====================================================================
static void test_unit_over_radio_lora_receives_the_collar_and_answers(void) {
  Rig r;
  r.radio.begin();
  BleSim ble;
  Unit unit(0x0401, &r.radio, &ble, 1);
  ble.set_connected(true);

  uint8_t f[kMaxFrameLen];
  const size_t n = raw_telemetry(f, 0x0401, 1, 0x06, -34603722, -58381592, 85, 2, nullptr, 0);
  r.chip.arrive(f, n, -97, 4);
  g_now = 2000;
  unit.tick(2000);
  TEST_ASSERT_TRUE(unit.link().online());
  TEST_ASSERT_EQUAL_INT(-97, unit.link().rssi_dbm());
  TEST_ASSERT_EQUAL_UINT32(1, r.chip.tx_count);                   // pidio REQUEST_TELEMETRY (no conoce el FW)
  TEST_ASSERT_TRUE(r.radio.transmitting());
}

static void test_supervisor_recovers_a_radio_whose_selftest_fails(void) {
  Rig r;
  r.radio.begin();
  SystemSim sys;
  Supervisor sup(&sys, &r.radio, false);
  UnitStats u;
  memset(&u, 0, sizeof(u));
  r.chip.selftest_ok = false;
  const uint32_t before = r.chip.configure_calls;
  uint32_t now = 0;
  for (; now < 2 * kCheckIntervalMs; now += 20) sup.tick(now, u);
  TEST_ASSERT_TRUE(r.chip.configure_calls > before);              // el supervisor la reinicializo
  TEST_ASSERT_EQUAL_UINT32(0, sys.restarts);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_begin_configures_and_starts_listening);
  RUN_TEST(test_begin_failure_leaves_the_radio_failed_and_inert);
  RUN_TEST(test_used_before_begin_is_safe);
  RUN_TEST(test_received_packet_is_delivered_with_its_link_quality);
  RUN_TEST(test_packets_are_fifo_and_each_keeps_its_own_quality);
  RUN_TEST(test_read_with_a_small_buffer_delivers_in_pieces_without_losing_bytes);
  RUN_TEST(test_bad_physical_crc_is_dropped_and_counted_and_listening_continues);
  RUN_TEST(test_oversize_packet_is_dropped_and_counted);
  RUN_TEST(test_queue_overflow_loses_the_newest_and_counts_it);
  RUN_TEST(test_chip_failing_to_rearm_reception_marks_the_radio_failed);
  RUN_TEST(test_send_transmits_without_blocking_and_is_busy_until_done);
  RUN_TEST(test_send_rejects_invalid_sizes);
  RUN_TEST(test_a_packet_that_already_arrived_survives_the_switch_to_transmit);
  RUN_TEST(test_transmit_that_never_finishes_times_out_and_the_radio_listens_again);
  RUN_TEST(test_tx_timeout_survives_clock_wraparound);
  RUN_TEST(test_chip_refusing_to_transmit_fails_the_send_and_keeps_listening);
  RUN_TEST(test_nothing_is_received_while_transmitting);
  RUN_TEST(test_failed_selftest_makes_it_unhealthy_and_recover_reconfigures);
  RUN_TEST(test_recover_discards_stale_packets_and_a_stuck_transmission);
  RUN_TEST(test_failed_recover_keeps_it_failed);
  RUN_TEST(test_unit_over_radio_lora_receives_the_collar_and_answers);
  RUN_TEST(test_supervisor_recovers_a_radio_whose_selftest_fails);
  return UNITY_END();
}
