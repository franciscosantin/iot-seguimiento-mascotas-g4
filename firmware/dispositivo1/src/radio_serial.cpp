#include "radio_serial.h"

#include <Arduino.h>

#include "config.h"

#if COLLAR_RADIO == COLLAR_RADIO_SERIAL

size_t RadioSerial::read(uint8_t* buf, size_t cap, ob::RxInfo*) {
  size_t n = 0;
  while (n < cap && Serial.available() > 0) buf[n++] = static_cast<uint8_t>(Serial.read());
  return n;
}

bool RadioSerial::send(const uint8_t* frame, size_t len) { return Serial.write(frame, len) == len; }

#endif
