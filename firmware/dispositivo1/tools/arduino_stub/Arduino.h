// Arduino de mentira para ejecutar src/main.cpp en la PC: reloj que maneja la prueba, y
// puerto serie y pines en memoria. Verifica el pegamento, no el hardware.
#pragma once

#include <ctype.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <string>

typedef uint8_t byte;

#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define DEC 10
#define HEX 16
#define A0 14
#define A7 21
#define PROGMEM

#ifndef PI
#define PI 3.1415926535897932384626433832795
#endif
#define TWO_PI 6.283185307179586476925286766559
#define radians(deg) ((deg) * 0.017453292519943295769236907684886)
#define degrees(rad) ((rad) * 57.295779513082320876798154814105)
#define sq(x) ((x) * (x))

class __FlashStringHelper;
#define F(s) (reinterpret_cast<const __FlashStringHelper*>(s))

unsigned long millis();
unsigned long micros();
void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t level);
int digitalRead(uint8_t pin);
int analogRead(uint8_t pin);
void tone(uint8_t pin, unsigned int frequency);
void noTone(uint8_t pin);

// ---- Puerto serie: `in` es lo que "escribe el usuario", `out` lo que imprime el firmware ----
class FakeSerial {
 public:
  void begin(unsigned long) {}
  int available() { return static_cast<int>(in.size()); }
  int read();
  size_t write(uint8_t b);
  size_t write(const uint8_t* data, size_t n);

  size_t print(const char* s);
  size_t print(const __FlashStringHelper* s) { return print(reinterpret_cast<const char*>(s)); }
  size_t print(char c);
  size_t print(unsigned char v, int base = DEC) { return print(static_cast<unsigned long>(v), base); }
  size_t print(int v, int base = DEC) { return print(static_cast<long>(v), base); }
  size_t print(unsigned int v, int base = DEC) { return print(static_cast<unsigned long>(v), base); }
  size_t print(long v, int base = DEC);
  size_t print(unsigned long v, int base = DEC);

  size_t println() { return print("\n"); }
  template <typename T>
  size_t println(T v) { return print(v) + println(); }

  std::string in;
  std::string out;
};

extern FakeSerial Serial;

// ---- Lo que la prueba controla y observa ----
namespace stub {

const int kPins = 32;
extern unsigned long now_ms;
extern int pin_level[kPins];     // ultimo digitalWrite, o lo que la prueba fija para digitalRead
extern int analog_value[kPins];
extern bool tone_on;
extern unsigned tone_starts;
extern bool wdt_enabled;
extern unsigned long wdt_resets;

}  // namespace stub
