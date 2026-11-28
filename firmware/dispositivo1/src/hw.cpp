#include "hw.h"

#include <Arduino.h>
#include <avr/wdt.h>

#include "battery.h"
#include "config.h"

namespace {

bool g_alert = false;

}  // namespace

void hw_begin() {
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  digitalWrite(LED_PIN, LOW);
#if GPS_SIMULATED
  pinMode(GPS_SIM_NOFIX_PIN, INPUT_PULLUP);
#endif
#if WATCHDOG_ENABLED
  wdt_enable(WDTO_8S);
#endif
}

void hw_watchdog_reset() {
#if WATCHDOG_ENABLED
  wdt_reset();
#endif
}

void hw_set_alert(bool on) {
  if (on == g_alert) return;
  g_alert = on;
  digitalWrite(LED_PIN, on ? HIGH : LOW);
  if (on) {
    tone(BUZZER_PIN, BUZZER_FREQ_HZ);
  } else {
    noTone(BUZZER_PIN);
  }
}

uint8_t hw_battery_pct() {
#if BATTERY_ENABLED
  return ob::battery_pct_from_adc(static_cast<uint16_t>(analogRead(BATTERY_PIN)), BATTERY_ADC_EMPTY,
                                  BATTERY_ADC_FULL);
#else
  return ob::kBatteryPctUnknown;
#endif
}

bool hw_gps_signal() {
#if GPS_SIMULATED
  return digitalRead(GPS_SIM_NOFIX_PIN) == HIGH;
#else
  return true;
#endif
}

// Una entrada analogica sin conectar y el reloj dan un valor distinto en cada arranque.
uint16_t hw_random_seed() {
  return static_cast<uint16_t>(analogRead(A7) ^ (micros() << 4) ^ kDevId);
}
