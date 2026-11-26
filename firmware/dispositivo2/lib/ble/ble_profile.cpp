#include "ble_profile.h"

namespace ob {

size_t ble_device_name(const uint8_t uid[kBleUidLen], char* out, size_t cap) {
  if (out == nullptr || uid == nullptr || cap < kBleNameMax) return 0;
  static const char kHex[] = "0123456789ABCDEF";
  out[0] = 'O';
  out[1] = 'B';
  out[2] = '-';
  out[3] = kHex[uid[kBleUidLen - 2] >> 4];
  out[4] = kHex[uid[kBleUidLen - 2] & 0x0F];
  out[5] = kHex[uid[kBleUidLen - 1] >> 4];
  out[6] = kHex[uid[kBleUidLen - 1] & 0x0F];
  out[7] = '\0';
  return 7;
}

static size_t put_num(uint8_t v, char* out) {
  size_t n = 0;
  if (v >= 100) out[n++] = static_cast<char>('0' + v / 100);
  if (v >= 10) out[n++] = static_cast<char>('0' + (v / 10) % 10);
  out[n++] = static_cast<char>('0' + v % 10);
  return n;
}

size_t ble_format_fw_version(uint8_t major, uint8_t minor, uint8_t patch, char* out, size_t cap) {
  if (out == nullptr || cap < kBleFwVersionMax) return 0;  // el peor caso (11 bytes) entra siempre
  size_t n = 0;
  n += put_num(major, out + n);
  out[n++] = '.';
  n += put_num(minor, out + n);
  out[n++] = '.';
  n += put_num(patch, out + n);
  return n;
}

}  // namespace ob
