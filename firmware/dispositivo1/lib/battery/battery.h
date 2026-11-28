// Convierte la lectura del conversor analogico en porcentaje de bateria, con una recta entre
// la lectura de bateria vacia y la de bateria llena.
#pragma once

#include <stdint.h>

namespace ob {

constexpr uint8_t kBatteryPctUnknown = 0xFF;

inline uint8_t battery_pct_from_adc(uint16_t adc, uint16_t adc_empty, uint16_t adc_full) {
  if (adc_full <= adc_empty) return kBatteryPctUnknown;
  if (adc <= adc_empty) return 0;
  if (adc >= adc_full) return 100;
  return static_cast<uint8_t>(static_cast<uint32_t>(adc - adc_empty) * 100 / (adc_full - adc_empty));
}

}  // namespace ob
