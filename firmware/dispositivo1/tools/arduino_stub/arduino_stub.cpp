#include <stdio.h>

#include <Arduino.h>

FakeSerial Serial;

namespace stub {

unsigned long now_ms = 0;
int pin_level[kPins] = {0};
int analog_value[kPins] = {0};
bool tone_on = false;
unsigned tone_starts = 0;
bool wdt_enabled = false;
unsigned long wdt_resets = 0;

}  // namespace stub

unsigned long millis() { return stub::now_ms; }
unsigned long micros() { return stub::now_ms * 1000UL; }

void pinMode(uint8_t pin, uint8_t mode) {
  if (mode == INPUT_PULLUP && pin < stub::kPins) stub::pin_level[pin] = HIGH;
}

void digitalWrite(uint8_t pin, uint8_t level) {
  if (pin < stub::kPins) stub::pin_level[pin] = level;
}

int digitalRead(uint8_t pin) { return pin < stub::kPins ? stub::pin_level[pin] : LOW; }
int analogRead(uint8_t pin) { return pin < stub::kPins ? stub::analog_value[pin] : 0; }

void tone(uint8_t, unsigned int) {
  stub::tone_on = true;
  ++stub::tone_starts;
}

void noTone(uint8_t) { stub::tone_on = false; }

// ---- Puerto serie ----
int FakeSerial::read() {
  if (in.empty()) return -1;
  const unsigned char c = static_cast<unsigned char>(in[0]);
  in.erase(0, 1);
  return c;
}

size_t FakeSerial::write(uint8_t b) {
  out.push_back(static_cast<char>(b));
  return 1;
}

size_t FakeSerial::write(const uint8_t* data, size_t n) {
  out.append(reinterpret_cast<const char*>(data), n);
  return n;
}

size_t FakeSerial::print(const char* s) {
  out.append(s);
  return strlen(s);
}

size_t FakeSerial::print(char c) {
  out.push_back(c);
  return 1;
}

size_t FakeSerial::print(long v, int base) {
  if (base == HEX) return print(static_cast<unsigned long>(v), HEX);
  char b[24];
  snprintf(b, sizeof(b), "%ld", v);
  return print(b);
}

size_t FakeSerial::print(unsigned long v, int base) {
  char b[24];
  snprintf(b, sizeof(b), base == HEX ? "%lX" : "%lu", v);
  return print(b);
}
