// Pruebas de RadioSim y BleSim. Si un simulador mintiera, todo lo que se pruebe
// encima (Unit) daria falsa confianza: por eso se prueban por separado.
#include <string.h>
#include <unity.h>

#include "ble_sim.h"
#include "radio_sim.h"

using namespace ob;

void setUp(void) {}
void tearDown(void) {}

// =====================================================================
// RadioSim
// =====================================================================
static void test_radio_feed_then_read_returns_same_bytes(void) {
  RadioSim r;
  const uint8_t in[] = {1, 2, 3, 4, 5};
  TEST_ASSERT_EQUAL_UINT32(5, r.feed(in, sizeof(in)));
  uint8_t out[16] = {0};
  RxInfo info;
  TEST_ASSERT_EQUAL_UINT32(5, r.read(out, sizeof(out), &info));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(in, out, 5);
  TEST_ASSERT_EQUAL_UINT32(0, r.read(out, sizeof(out), &info));  // vacio: no hay mas
}

static void test_radio_read_in_small_pieces_keeps_order(void) {
  RadioSim r;
  uint8_t in[100];
  for (int i = 0; i < 100; ++i) in[i] = static_cast<uint8_t>(i);
  r.feed(in, sizeof(in));
  uint8_t got[100];
  size_t total = 0;
  while (total < 100) {
    const size_t n = r.read(got + total, 7, nullptr);  // de a 7 bytes, info opcional
    TEST_ASSERT_TRUE(n > 0);
    total += n;
  }
  TEST_ASSERT_EQUAL_UINT8_ARRAY(in, got, 100);
}

static void test_radio_ring_wraps_around_correctly(void) {
  RadioSim r;
  uint8_t a[200], out[200];
  for (int i = 0; i < 200; ++i) a[i] = static_cast<uint8_t>(i);
  // Varias vueltas del buffer circular (capacidad 256).
  for (int round = 0; round < 5; ++round) {
    TEST_ASSERT_EQUAL_UINT32(200, r.feed(a, 200));
    TEST_ASSERT_EQUAL_UINT32(200, r.read(out, 200, nullptr));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(a, out, 200);
  }
  TEST_ASSERT_EQUAL_UINT32(0, r.rx_overflow());
}

static void test_radio_overflow_drops_the_rest_and_counts_it(void) {
  RadioSim r;
  uint8_t big[kRadioSimRxCapacity + 40];
  memset(big, 0xAB, sizeof(big));
  TEST_ASSERT_EQUAL_UINT32(kRadioSimRxCapacity, r.feed(big, sizeof(big)));
  TEST_ASSERT_EQUAL_UINT32(40, r.rx_overflow());
  TEST_ASSERT_EQUAL_UINT32(0, r.feed(big, 1));  // sigue lleno
  TEST_ASSERT_EQUAL_UINT32(41, r.rx_overflow());
}

static void test_radio_reports_link_quality(void) {
  RadioSim r;
  r.set_link_quality(-101, 5);
  RxInfo info;
  uint8_t b[1];
  r.read(b, 1, &info);
  TEST_ASSERT_EQUAL_INT(-101, info.rssi_dbm);
  TEST_ASSERT_EQUAL_INT(5, info.snr_db);
}

static void test_radio_send_is_fifo_and_exact(void) {
  RadioSim r;
  const uint8_t f1[] = {0xAA, 0x55, 1};
  const uint8_t f2[] = {0xAA, 0x55, 2, 2};
  TEST_ASSERT_TRUE(r.send(f1, sizeof(f1)));
  TEST_ASSERT_TRUE(r.send(f2, sizeof(f2)));
  TEST_ASSERT_EQUAL_UINT8(2, r.sent_pending());
  uint8_t out[kMaxFrameLen];
  size_t n = 0;
  TEST_ASSERT_TRUE(r.take_sent(out, sizeof(out), &n));
  TEST_ASSERT_EQUAL_UINT32(3, n);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(f1, out, 3);
  TEST_ASSERT_TRUE(r.take_sent(out, sizeof(out), &n));
  TEST_ASSERT_EQUAL_UINT32(4, n);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(f2, out, 4);
  TEST_ASSERT_FALSE(r.take_sent(out, sizeof(out), &n));
  TEST_ASSERT_EQUAL_UINT32(2, r.sent_total());
}

static void test_radio_send_rejects_bad_input(void) {
  RadioSim r;
  uint8_t big[kMaxFrameLen + 1] = {0};
  TEST_ASSERT_FALSE(r.send(nullptr, 5));
  TEST_ASSERT_FALSE(r.send(big, 0));
  TEST_ASSERT_FALSE(r.send(big, sizeof(big)));  // mas que una trama maxima
  TEST_ASSERT_TRUE(r.send(big, kMaxFrameLen));  // justo el maximo: entra
  TEST_ASSERT_EQUAL_UINT8(1, r.sent_pending());
}

static void test_radio_tx_queue_full_refuses_and_keeps_pending(void) {
  RadioSim r;
  uint8_t f[4] = {0xAA, 0x55, 0, 0};
  for (uint8_t i = 0; i < kRadioSimTxSlots; ++i) {
    f[2] = i;
    TEST_ASSERT_TRUE(r.send(f, sizeof(f)));
  }
  f[2] = 99;
  TEST_ASSERT_FALSE(r.send(f, sizeof(f)));  // llena: se rechaza, no se pisa lo pendiente
  TEST_ASSERT_EQUAL_UINT32(1, r.tx_overflow());
  uint8_t out[kMaxFrameLen];
  size_t n;
  TEST_ASSERT_TRUE(r.take_sent(out, sizeof(out), &n));
  TEST_ASSERT_EQUAL_UINT8(0, out[2]);  // la primera sigue siendo la mas antigua
  TEST_ASSERT_TRUE(r.send(f, sizeof(f)));  // y ahora hay un lugar
}

static void test_radio_injected_send_failure(void) {
  RadioSim r;
  const uint8_t f[] = {0xAA, 0x55, 1, 2};
  r.set_send_fails(true);
  TEST_ASSERT_FALSE(r.send(f, sizeof(f)));
  TEST_ASSERT_EQUAL_UINT8(0, r.sent_pending());
  r.set_send_fails(false);
  TEST_ASSERT_TRUE(r.send(f, sizeof(f)));
}

static void test_radio_take_sent_with_small_buffer_does_not_lose_the_frame(void) {
  RadioSim r;
  const uint8_t f[] = {0xAA, 0x55, 1, 2, 3, 4};
  r.send(f, sizeof(f));
  uint8_t small[3];
  size_t n = 0;
  TEST_ASSERT_FALSE(r.take_sent(small, sizeof(small), &n));
  TEST_ASSERT_EQUAL_UINT8(1, r.sent_pending());  // sigue ahi
}

// =====================================================================
// BleSim
// =====================================================================
static void test_ble_write_needs_connection(void) {
  BleSim b;
  const uint8_t w[5] = {1, 0, 1, 10, 0};
  TEST_ASSERT_FALSE(b.write_command(w, sizeof(w)));
  b.set_connected(true);
  TEST_ASSERT_TRUE(b.write_command(w, sizeof(w)));
}

static void test_ble_writes_are_fifo_and_keep_their_length(void) {
  BleSim b;
  b.set_connected(true);
  const uint8_t w1[5] = {1, 0, 1, 10, 0};
  const uint8_t w2[3] = {9, 9, 9};  // largo equivocado: debe llegar tal cual
  b.write_command(w1, sizeof(w1));
  b.write_command(w2, sizeof(w2));
  uint8_t buf[32];
  TEST_ASSERT_EQUAL_UINT32(5, b.take_command_write(buf, sizeof(buf)));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(w1, buf, 5);
  TEST_ASSERT_EQUAL_UINT32(3, b.take_command_write(buf, sizeof(buf)));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(w2, buf, 3);
  TEST_ASSERT_EQUAL_UINT32(0, b.take_command_write(buf, sizeof(buf)));
}

static void test_ble_write_queue_full_and_long_writes_are_truncated(void) {
  BleSim b;
  b.set_connected(true);
  uint8_t w[100];
  memset(w, 7, sizeof(w));
  for (uint8_t i = 0; i < kBleSimWriteSlots; ++i) TEST_ASSERT_TRUE(b.write_command(w, 100));
  TEST_ASSERT_FALSE(b.write_command(w, 5));  // llena
  uint8_t buf[64];
  TEST_ASSERT_EQUAL_UINT32(kBleSimWriteMax, b.take_command_write(buf, sizeof(buf)));  // truncada
}

static void test_ble_disconnect_discards_unread_writes(void) {
  BleSim b;
  b.set_connected(true);
  const uint8_t w[5] = {1, 0, 1, 10, 0};
  b.write_command(w, sizeof(w));
  b.set_connected(false);
  uint8_t buf[32];
  TEST_ASSERT_EQUAL_UINT32(0, b.take_command_write(buf, sizeof(buf)));
}

static void test_ble_publish_keeps_value_and_notifies_only_if_connected(void) {
  BleSim b;
  uint8_t loc[kBleLocationLen], st[kBleStatusLen];
  memset(loc, 0x11, sizeof(loc));
  memset(st, 0x22, sizeof(st));
  TEST_ASSERT_FALSE(b.has_location());
  b.publish_location(loc);
  b.publish_status(st);
  TEST_ASSERT_TRUE(b.has_location());
  TEST_ASSERT_TRUE(b.has_status());
  TEST_ASSERT_EQUAL_UINT8_ARRAY(loc, b.location_value(), kBleLocationLen);  // un READ lo ve
  TEST_ASSERT_EQUAL_UINT32(0, b.location_notifies());  // pero sin app nadie fue notificado
  TEST_ASSERT_EQUAL_UINT32(0, b.status_notifies());
  b.set_connected(true);
  b.publish_location(loc);
  b.publish_status(st);
  TEST_ASSERT_EQUAL_UINT32(1, b.location_notifies());
  TEST_ASSERT_EQUAL_UINT32(1, b.status_notifies());
}

static void test_ble_acks_are_fifo_and_lost_without_connection(void) {
  BleSim b;
  const uint8_t a1[3] = {1, 0, 0};
  const uint8_t a2[3] = {2, 0, 3};
  b.notify_command_ack(a1);  // sin conexion: se pierde
  TEST_ASSERT_EQUAL_UINT32(1, b.acks_lost());
  TEST_ASSERT_EQUAL_UINT8(0, b.acks_pending());
  b.set_connected(true);
  b.notify_command_ack(a1);
  b.notify_command_ack(a2);
  uint8_t out[3];
  TEST_ASSERT_TRUE(b.take_ack(out));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(a1, out, 3);
  TEST_ASSERT_TRUE(b.take_ack(out));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(a2, out, 3);
  TEST_ASSERT_FALSE(b.take_ack(out));
  TEST_ASSERT_EQUAL_UINT32(2, b.ack_notifies());
}

static void test_ble_ack_queue_overflow_is_counted(void) {
  BleSim b;
  b.set_connected(true);
  const uint8_t a[3] = {1, 0, 0};
  for (uint8_t i = 0; i < kBleSimAckSlots; ++i) b.notify_command_ack(a);
  TEST_ASSERT_EQUAL_UINT32(0, b.acks_lost());
  b.notify_command_ack(a);
  TEST_ASSERT_EQUAL_UINT32(1, b.acks_lost());
  TEST_ASSERT_EQUAL_UINT8(kBleSimAckSlots, b.acks_pending());
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_radio_feed_then_read_returns_same_bytes);
  RUN_TEST(test_radio_read_in_small_pieces_keeps_order);
  RUN_TEST(test_radio_ring_wraps_around_correctly);
  RUN_TEST(test_radio_overflow_drops_the_rest_and_counts_it);
  RUN_TEST(test_radio_reports_link_quality);
  RUN_TEST(test_radio_send_is_fifo_and_exact);
  RUN_TEST(test_radio_send_rejects_bad_input);
  RUN_TEST(test_radio_tx_queue_full_refuses_and_keeps_pending);
  RUN_TEST(test_radio_injected_send_failure);
  RUN_TEST(test_radio_take_sent_with_small_buffer_does_not_lose_the_frame);
  RUN_TEST(test_ble_write_needs_connection);
  RUN_TEST(test_ble_writes_are_fifo_and_keep_their_length);
  RUN_TEST(test_ble_write_queue_full_and_long_writes_are_truncated);
  RUN_TEST(test_ble_disconnect_discards_unread_writes);
  RUN_TEST(test_ble_publish_keeps_value_and_notifies_only_if_connected);
  RUN_TEST(test_ble_acks_are_fifo_and_lost_without_connection);
  RUN_TEST(test_ble_ack_queue_overflow_is_counted);
  return UNITY_END();
}
