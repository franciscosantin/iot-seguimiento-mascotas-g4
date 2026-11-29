// Firmware del collar (Arduino Nano) - Grupo 4, "Buscar y guiar".
// Este archivo es solo pegamento con Arduino: lee el hardware, llama a Collar::tick() y
// aplica la salida del aviso. Todo lo que decide algo vive en lib/ y se prueba en la PC.
#include <Arduino.h>

#include "collar.h"
#include "config.h"
#include "diag.h"
#include "gps.h"
#include "hw.h"

#if COLLAR_RADIO == COLLAR_RADIO_CONSOLE
#include "console_io.h"
#include "radio_console.h"
static RadioConsole g_radio;
#elif COLLAR_RADIO == COLLAR_RADIO_SERIAL
#include "radio_serial.h"
static RadioSerial g_radio;
#else
#include "radio_sx1278.h"
static RadioSx1278 g_radio;
#endif

static ob::Collar* g_collar = nullptr;

void setup() {
  hw_begin();
  Serial.begin(SERIAL_BAUD);
  gps_begin();

  const ob::CollarConfig cfg = {kDevId,
                                COLLAR_FW_MAJOR,
                                COLLAR_FW_MINOR,
                                COLLAR_FW_PATCH,
                                TELEMETRY_INTERVAL_S,
                                TELEMETRY_JITTER_PCT,
                                ACK_DELAY_MS};
  static ob::Collar collar(cfg, &g_radio, hw_random_seed());
  g_collar = &collar;

#if COLLAR_RADIO != COLLAR_RADIO_SERIAL
  diag_banner();
#endif
#if COLLAR_RADIO == COLLAR_RADIO_CONSOLE
  console_begin(&g_radio, g_collar);
  Serial.println(F("Escribi help, o pega una trama en hexadecimal."));
#elif COLLAR_RADIO == COLLAR_RADIO_LORA
  // Si la radio no inicia el collar sigue andando: la logica la reintenta cada 5 s.
  if (!g_radio.begin()) Serial.println(F("error: la radio LoRa no inicio (se reintenta)"));
#endif
}

void loop() {
  hw_watchdog_reset();
  const uint32_t now = millis();

  gps_poll(now);
#if COLLAR_RADIO == COLLAR_RADIO_CONSOLE
  console_poll(now);
#endif

  g_collar->tick(now, gps_reading(), hw_battery_pct());
  hw_set_alert(g_collar->alert_on(now));

#if COLLAR_RADIO == COLLAR_RADIO_LORA
  // Una linea de diagnostico por cada telemetria transmitida.
  static uint32_t logged = 0;
  if (g_collar->stats().telemetry_sent != logged) {
    logged = g_collar->stats().telemetry_sent;
    diag_status(*g_collar, now);
  }
#endif
}
