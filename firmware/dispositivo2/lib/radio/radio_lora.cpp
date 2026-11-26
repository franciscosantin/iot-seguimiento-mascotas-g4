#include "radio_lora.h"

#include <string.h>

namespace ob {

RadioLoRa::RadioLoRa(ILoRaChip* chip, Clock clock)
    : chip_(chip), clock_(clock), state_(State::Failed), tx_start_ms_(0), q_head_(0), q_count_(0) {
  memset(queue_, 0, sizeof(queue_));
  memset(&stats_, 0, sizeof(stats_));
}

void RadioLoRa::clear_queue() {
  q_head_ = 0;
  q_count_ = 0;
}

void RadioLoRa::enter_rx() {
  if (chip_->start_receive()) {
    state_ = State::Rx;
  } else {
    ++stats_.chip_failures;
    state_ = State::Failed;  // sordo: healthy() lo informa y el Supervisor reinicializa
  }
}

bool RadioLoRa::begin() {
  clear_queue();
  if (!chip_->configure()) {
    state_ = State::Failed;
    return false;
  }
  enter_rx();
  return state_ == State::Rx;
}

bool RadioLoRa::recover() { return begin(); }

bool RadioLoRa::healthy() { return state_ != State::Failed && chip_->selftest(); }

// Pasa UN paquete listo del chip a la cola y vuelve a armar la recepcion.
void RadioLoRa::drain_rx() {
  uint8_t tmp[kMaxFrameLen];
  int8_t rssi = 0, snr = 0;
  const size_t n = chip_->read_packet(tmp, sizeof(tmp), &rssi, &snr);
  enter_rx();  // siempre se vuelve a escuchar, haya servido el paquete o no

  if (n == 0) { ++stats_.rx_invalid; return; }
  if (n > sizeof(tmp)) { ++stats_.rx_oversize; return; }
  if (q_count_ >= kLoRaRxQueueSlots) { ++stats_.rx_overflow; return; }

  Packet& p = queue_[(q_head_ + q_count_) % kLoRaRxQueueSlots];
  memcpy(p.data, tmp, n);
  p.len = static_cast<uint8_t>(n);
  p.offset = 0;
  p.rssi_dbm = rssi;
  p.snr_db = snr;
  ++q_count_;
  ++stats_.rx_packets;
}

void RadioLoRa::service() {
  if (state_ == State::Tx) {
    if (chip_->transmit_done()) {
      chip_->finish_transmit();
      enter_rx();
    } else if (clock_() - tx_start_ms_ >= kLoRaTxTimeoutMs) {  // uint32 sin signo: sigue bien al dar la vuelta millis()
      ++stats_.tx_timeouts;
      chip_->finish_transmit();  // aborta lo que quede
      enter_rx();
    }
  }
  if (state_ == State::Rx && chip_->packet_ready()) drain_rx();
}

size_t RadioLoRa::read(uint8_t* buf, size_t cap, RxInfo* info) {
  service();
  if (q_count_ == 0 || buf == nullptr || cap == 0) return 0;

  Packet& p = queue_[q_head_];
  const size_t left = static_cast<size_t>(p.len - p.offset);
  const size_t n = left < cap ? left : cap;
  memcpy(buf, p.data + p.offset, n);
  if (info != nullptr) {
    info->rssi_dbm = p.rssi_dbm;
    info->snr_db = p.snr_db;
  }
  p.offset = static_cast<uint8_t>(p.offset + n);
  if (p.offset >= p.len) {  // paquete entregado completo
    q_head_ = static_cast<uint8_t>((q_head_ + 1) % kLoRaRxQueueSlots);
    --q_count_;
  }
  return n;
}

bool RadioLoRa::send(const uint8_t* frame, size_t len) {
  if (frame == nullptr || len == 0 || len > kMaxFrameLen) return false;
  service();
  if (state_ == State::Failed) return false;
  if (state_ == State::Tx) {
    ++stats_.tx_busy;
    return false;
  }
  // service() ya paso a la cola lo que habia llegado: no se pierde un paquete por transmitir.

  if (!chip_->start_transmit(frame, len)) {
    ++stats_.chip_failures;
    enter_rx();  // por las dudas, que el chip quede escuchando
    return false;
  }
  state_ = State::Tx;
  tx_start_ms_ = clock_();
  ++stats_.tx_started;
  return true;
}

}  // namespace ob
