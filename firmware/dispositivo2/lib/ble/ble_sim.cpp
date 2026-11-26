#include "ble_sim.h"

#include <string.h>

namespace ob {

BleSim::BleSim()
    : connected_(false),
      has_location_(false),
      has_status_(false),
      write_head_(0),
      write_count_(0),
      ack_head_(0),
      ack_count_(0),
      location_notifies_(0),
      status_notifies_(0),
      ack_notifies_(0),
      acks_lost_(0) {
  memset(location_, 0, sizeof(location_));
  memset(status_, 0, sizeof(status_));
  memset(writes_, 0, sizeof(writes_));
  memset(write_len_, 0, sizeof(write_len_));
  memset(acks_, 0, sizeof(acks_));
}

void BleSim::set_connected(bool connected) {
  connected_ = connected;
  if (!connected) {
    // Al desconectarse, lo que la app habia escrito sin que se leyera se pierde.
    write_head_ = 0;
    write_count_ = 0;
  }
}

bool BleSim::write_command(const uint8_t* data, size_t len) {
  if (!connected_ || data == nullptr || write_count_ >= kBleSimWriteSlots) return false;
  const uint8_t slot = static_cast<uint8_t>((write_head_ + write_count_) % kBleSimWriteSlots);
  const size_t n = (len > kBleSimWriteMax) ? kBleSimWriteMax : len;
  memcpy(writes_[slot], data, n);
  write_len_[slot] = n;
  ++write_count_;
  return true;
}

bool BleSim::take_ack(uint8_t out[kBleAckLen]) {
  if (ack_count_ == 0 || out == nullptr) return false;
  memcpy(out, acks_[ack_head_], kBleAckLen);
  ack_head_ = static_cast<uint8_t>((ack_head_ + 1) % kBleSimAckSlots);
  --ack_count_;
  return true;
}

void BleSim::publish_location(const uint8_t data[kBleLocationLen]) {
  memcpy(location_, data, kBleLocationLen);
  has_location_ = true;
  if (connected_) ++location_notifies_;
}

void BleSim::publish_status(const uint8_t data[kBleStatusLen]) {
  memcpy(status_, data, kBleStatusLen);
  has_status_ = true;
  if (connected_) ++status_notifies_;
}

void BleSim::notify_command_ack(const uint8_t data[kBleAckLen]) {
  if (!connected_ || ack_count_ >= kBleSimAckSlots) {
    ++acks_lost_;
    return;
  }
  const uint8_t slot = static_cast<uint8_t>((ack_head_ + ack_count_) % kBleSimAckSlots);
  memcpy(acks_[slot], data, kBleAckLen);
  ++ack_count_;
  ++ack_notifies_;
}

size_t BleSim::take_command_write(uint8_t* buf, size_t cap) {
  if (write_count_ == 0 || buf == nullptr) return 0;
  const size_t n = (write_len_[write_head_] > cap) ? cap : write_len_[write_head_];
  memcpy(buf, writes_[write_head_], n);
  write_head_ = static_cast<uint8_t>((write_head_ + 1) % kBleSimWriteSlots);
  --write_count_;
  return n;
}

}  // namespace ob
