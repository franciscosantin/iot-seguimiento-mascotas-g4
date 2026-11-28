#include "radio_console.h"

#include <Arduino.h>

#include "config.h"
#include "diag.h"

#if COLLAR_RADIO == COLLAR_RADIO_CONSOLE

void RadioConsole::inject(const uint8_t* data, size_t n) {
  if (pos_ == len_) pos_ = len_ = 0;
  for (size_t i = 0; i < n && len_ < sizeof(rx_); ++i) rx_[len_++] = data[i];
}

size_t RadioConsole::read(uint8_t* buf, size_t cap, ob::RxInfo*) {
  size_t n = 0;
  while (n < cap && pos_ < len_) buf[n++] = rx_[pos_++];
  return n;
}

bool RadioConsole::send(const uint8_t* frame, size_t len) {
  diag_frame(F("TX"), frame, len);
  return true;
}

#endif
