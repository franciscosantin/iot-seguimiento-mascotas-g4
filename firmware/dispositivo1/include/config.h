// Configuracion del collar. Nada de esto es secreto: el collar solo habla con la unidad por
// radio y no lleva credenciales. Para cambiar un valor sin tocar este archivo, redefinirlo
// en include/config_local.h, que no se sube al repositorio.
#pragma once

#include <stdint.h>

#if __has_include("config_local.h")
#include "config_local.h"
#endif

// ---- Identidad ----
// DEV_ID = (numero de grupo << 8) | numero de collar. La unidad debe tener el mismo.
#ifndef COLLAR_GROUP_NUMBER
#define COLLAR_GROUP_NUMBER 4
#endif
#ifndef COLLAR_NUMBER
#define COLLAR_NUMBER 1
#endif
constexpr uint16_t kDevId = static_cast<uint16_t>((COLLAR_GROUP_NUMBER << 8) | COLLAR_NUMBER);

#ifndef COLLAR_FW_MAJOR
#define COLLAR_FW_MAJOR 1
#endif
#ifndef COLLAR_FW_MINOR
#define COLLAR_FW_MINOR 0
#endif
#ifndef COLLAR_FW_PATCH
#define COLLAR_FW_PATCH 0
#endif

// ---- Radio ----
// 0 = consola de texto por el monitor serie (proyecto Wokwi, desarrollo)
// 1 = RadioSim de la especificacion: tramas crudas por el puerto serie, 115200 8N1
// 2 = modulo LoRa SX1278 (placa)
#define COLLAR_RADIO_CONSOLE 0
#define COLLAR_RADIO_SERIAL 1
#define COLLAR_RADIO_LORA 2
#ifndef COLLAR_RADIO
#define COLLAR_RADIO COLLAR_RADIO_CONSOLE
#endif

#ifndef SERIAL_BAUD
#define SERIAL_BAUD 115200
#endif

// Parametros fisicos comunes a todos los grupos; los pines son los del cableado propio.
#define LORA_FREQUENCY_HZ 433175000L
#define LORA_BANDWIDTH_HZ 125000L
#define LORA_SPREADING_FACTOR 7
#define LORA_CODING_RATE_DENOMINATOR 5
#define LORA_SYNC_WORD 0x12
#define LORA_TX_POWER_DBM 14
#define LORA_PREAMBLE_SYMBOLS 8
#ifndef LORA_NSS_PIN
#define LORA_NSS_PIN 10
#endif
#ifndef LORA_RST_PIN
#define LORA_RST_PIN 9
#endif
#ifndef LORA_DIO0_PIN
#define LORA_DIO0_PIN 2
#endif

// ---- Telemetria ----
#ifndef TELEMETRY_INTERVAL_S
#define TELEMETRY_INTERVAL_S 10
#endif
// Desfase aleatorio del periodo, en +/- por ciento. 0 = periodo exacto.
#ifndef TELEMETRY_JITTER_PCT
#define TELEMETRY_JITTER_PCT 10
#endif
// Espera antes de transmitir un ACK: le da tiempo a una unidad half-duplex a volver a escuchar.
#ifndef ACK_DELAY_MS
#if COLLAR_RADIO == COLLAR_RADIO_LORA
#define ACK_DELAY_MS 50
#else
#define ACK_DELAY_MS 0
#endif
#endif

// ---- GPS ----
// 1 = posicion generada desde la ruta pregrabada; 0 = modulo NEO-6M por puerto serie.
#ifndef GPS_SIMULATED
#if COLLAR_RADIO == COLLAR_RADIO_LORA
#define GPS_SIMULATED 0
#else
#define GPS_SIMULATED 1
#endif
#endif
#ifndef GPS_SIM_SECONDS_PER_LEG
#define GPS_SIM_SECONDS_PER_LEG 30
#endif
// Llave "GPS sin senal" de la simulacion: a masa = sin senal.
#ifndef GPS_SIM_NOFIX_PIN
#define GPS_SIM_NOFIX_PIN 7
#endif
#ifndef GPS_RX_PIN
#define GPS_RX_PIN 4
#endif
#ifndef GPS_TX_PIN
#define GPS_TX_PIN 3
#endif
#ifndef GPS_BAUD
#define GPS_BAUD 9600
#endif

// ---- Aviso sonoro y luminoso ----
#ifndef BUZZER_PIN
#define BUZZER_PIN 5
#endif
#ifndef BUZZER_FREQ_HZ
#define BUZZER_FREQ_HZ 2000
#endif
#ifndef LED_PIN
#define LED_PIN 6
#endif

// ---- Bateria ----
// 0 = sin medicion: se informa "desconocida" (0xFF), que la especificacion permite. Con 1 se
// lee BATTERY_PIN (placa con divisor resistivo) y se convierte con una recta entre la lectura
// de bateria vacia y la de bateria llena (0..1023).
#ifndef BATTERY_ENABLED
#define BATTERY_ENABLED 0
#endif
#ifndef BATTERY_PIN
#define BATTERY_PIN A0
#endif
#ifndef BATTERY_ADC_EMPTY
#define BATTERY_ADC_EMPTY 0
#endif
#ifndef BATTERY_ADC_FULL
#define BATTERY_ADC_FULL 1023
#endif

// ---- Supervision ----
// Watchdog de hardware de 8 s: si el loop se cuelga, el collar se reinicia solo.
#ifndef WATCHDOG_ENABLED
#define WATCHDOG_ENABLED 1
#endif
