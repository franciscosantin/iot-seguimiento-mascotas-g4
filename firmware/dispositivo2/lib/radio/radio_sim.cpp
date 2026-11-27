#include "radio_sim.h"

#include <string.h>

namespace ob {

RadioSim::RadioSim()
    : rx_head_(0),
      rx_count_(0),
      rssi_dbm_(-90),
      snr_db_(7),
      send_fails_(false),
      healthy_(true),
      recover_ok_(true),
      recover_calls_(0),
      tx_head_(0),
      tx_count_(0),
      sent_total_(0),
      rx_overflow_(0),
      tx_overflow_(0) {
  memset(rx_, 0, sizeof(rx_));
  memset(tx_, 0, sizeof(tx_));
  memset(tx_len_, 0, sizeof(tx_len_));
}

size_t RadioSim::feed(const uint8_t* data, size_t len) {
  if (data == nullptr) return 0;
  size_t accepted = 0;
  for (size_t i = 0; i < len; ++i) {
    if (rx_count_ >= kRadioSimRxCapacity) {
      rx_overflow_ += static_cast<uint32_t>(len - i);  // el resto se pierde
      break;
    }
    rx_[(rx_head_ + rx_count_) % kRadioSimRxCapacity] = data[i];
    ++rx_count_;
    ++accepted;
  }
  return accepted;
}

void RadioSim::set_link_quality(int8_t rssi_dbm, int8_t snr_db) {
  rssi_dbm_ = rssi_dbm;
  snr_db_ = snr_db;
}

void RadioSim::set_send_fails(bool fails) { send_fails_ = fails; }

bool RadioSim::recover() {
  ++recover_calls_;
  if (!recover_ok_) return false;
  healthy_ = true;       // un modulo reinicializado vuelve a estar sano...
  send_fails_ = false;   // ...y a transmitir
  return true;
}

size_t RadioSim::read(uint8_t* buf, size_t cap, RxInfo* info) {
  if (info != nullptr) {
    info->rssi_dbm = rssi_dbm_;
    info->snr_db = snr_db_;
  }
  if (buf == nullptr) return 0;
  size_t n = 0;
  while (n < cap && rx_count_ > 0) {
    buf[n++] = rx_[rx_head_];
    rx_head_ = (rx_head_ + 1) % kRadioSimRxCapacity;
    --rx_count_;
  }
  return n;
}

bool RadioSim::send(const uint8_t* frame, size_t len) {
  if (frame == nullptr || len == 0 || len > kMaxFrameLen) return false;
  if (send_fails_) return false;
  if (tx_count_ >= kRadioSimTxSlots) {
    ++tx_overflow_;  // la radio esta "ocupada": no se pisa lo pendiente
    return false;
  }
  const uint8_t slot = static_cast<uint8_t>((tx_head_ + tx_count_) % kRadioSimTxSlots);
  memcpy(tx_[slot], frame, len);
  tx_len_[slot] = len;
  ++tx_count_;
  ++sent_total_;
  return true;
}

bool RadioSim::take_sent(uint8_t* out, size_t cap, size_t* len) {
  if (tx_count_ == 0 || out == nullptr || len == nullptr) return false;
  const size_t n = tx_len_[tx_head_];
  if (n > cap) return false;  // no se pierde la trama: sigue en la cola
  memcpy(out, tx_[tx_head_], n);
  *len = n;
  tx_head_ = static_cast<uint8_t>((tx_head_ + 1) % kRadioSimTxSlots);
  --tx_count_;
  return true;
}

}  // namespace ob
