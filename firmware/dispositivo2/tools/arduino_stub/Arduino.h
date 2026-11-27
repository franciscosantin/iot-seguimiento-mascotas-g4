// "Arduino.h" FALSO, solo para ejecutar src/main.cpp en la PC (make check-main).
// Imita unicamente lo que main.cpp usa. NO es el Arduino real: que esto compile no
// garantiza que compile para el ESP32 (nombres, firmas y versiones pueden diferir).
#pragma once
#include <stddef.h>
#include <stdint.h>

#define SERIAL_8N1 0x800001cu

class HardwareSerial {
 public:
  void begin(unsigned long baud, uint32_t config = SERIAL_8N1, int8_t rx_pin = -1, int8_t tx_pin = -1);
  int available();
  int read();
  size_t write(const uint8_t* buf, size_t len);
  size_t println(const char* s);
};

extern HardwareSerial Serial;
extern HardwareSerial Serial2;
unsigned long millis();

void setup();
void loop();
