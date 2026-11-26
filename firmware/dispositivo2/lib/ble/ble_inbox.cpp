#include "ble_inbox.h"

#include <string.h>

namespace ob {

BleWriteInbox::BleWriteInbox() : head_(0), count_(0), dropped_(0), truncated_(0) {
  memset(data_, 0, sizeof(data_));
  memset(len_, 0, sizeof(len_));
}

bool BleWriteInbox::push(const uint8_t* data, size_t len) {
  if (data == nullptr && len > 0) return false;
  if (count_ >= kBleInboxSlots) {
    ++dropped_;
    return false;
  }
  const uint8_t slot = static_cast<uint8_t>((head_ + count_) % kBleInboxSlots);
  size_t n = len;
  if (n > kBleInboxMaxWrite) {
    n = kBleInboxMaxWrite;
    ++truncated_;
  }
  if (n > 0) memcpy(data_[slot], data, n);
  len_[slot] = n;
  ++count_;
  return true;
}

size_t BleWriteInbox::pop(uint8_t* buf, size_t cap) {
  if (count_ == 0 || buf == nullptr) return 0;
  const size_t n = (len_[head_] > cap) ? cap : len_[head_];
  memcpy(buf, data_[head_], n);
  head_ = static_cast<uint8_t>((head_ + 1) % kBleInboxSlots);
  --count_;
  return n;
}

void BleWriteInbox::clear() {
  head_ = 0;
  count_ = 0;
}

}  // namespace ob
