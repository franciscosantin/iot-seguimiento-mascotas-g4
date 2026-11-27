// Chip LoRa falso para probar RadioLoRa en la PC: el test decide que llega, cuando
// termina una transmision y que falla.
#pragma once

#include <string.h>

#include "lora_chip.h"

namespace ob {

class FakeLoRaChip : public ILoRaChip {
 public:
  FakeLoRaChip()
      : configure_ok(true), selftest_ok(true), start_receive_ok(true), start_transmit_ok(true),
        configure_calls(0), start_receive_calls(0), finish_tx_calls(0), transmitting(false), tx_done(false),
        tx_count(0), rx_len(0), rx_ready(false), rx_rssi(-90), rx_snr(7), rx_crc_bad(false) {
    memset(tx, 0, sizeof(tx));
    memset(rx, 0, sizeof(rx));
    tx_len = 0;
  }

  // ---- control del test ----
  void arrive(const uint8_t* d, size_t n, int8_t rssi = -90, int8_t snr = 7, bool crc_bad = false) {
    memcpy(rx, d, n);
    rx_len = n;
    rx_ready = true;
    rx_rssi = rssi;
    rx_snr = snr;
    rx_crc_bad = crc_bad;
  }
  void finish_transmission() { tx_done = true; }

  bool configure_ok, selftest_ok, start_receive_ok, start_transmit_ok;
  uint32_t configure_calls, start_receive_calls, finish_tx_calls;
  bool transmitting, tx_done;
  uint8_t tx[256];
  size_t tx_len;
  uint32_t tx_count;

  // ---- ILoRaChip ----
  bool configure() override { ++configure_calls; transmitting = false; rx_ready = false; return configure_ok; }
  bool selftest() override { return selftest_ok; }
  bool start_receive() override { ++start_receive_calls; return start_receive_ok; }
  bool packet_ready() override { return rx_ready && !transmitting; }
  size_t read_packet(uint8_t* buf, size_t cap, int8_t* rssi, int8_t* snr) override {
    rx_ready = false;
    *rssi = rx_rssi;
    *snr = rx_snr;
    if (rx_crc_bad) return 0;
    if (rx_len > cap) return rx_len;
    memcpy(buf, rx, rx_len);
    return rx_len;
  }
  bool start_transmit(const uint8_t* b, size_t n) override {
    if (!start_transmit_ok) return false;
    memcpy(tx, b, n);
    tx_len = n;
    ++tx_count;
    transmitting = true;
    tx_done = false;
    return true;
  }
  bool transmit_done() override { return transmitting && tx_done; }
  void finish_transmit() override { ++finish_tx_calls; transmitting = false; tx_done = false; }

 private:
  uint8_t rx[256];
  size_t rx_len;
  bool rx_ready;
  int8_t rx_rssi, rx_snr;
  bool rx_crc_bad;
};

}  // namespace ob
