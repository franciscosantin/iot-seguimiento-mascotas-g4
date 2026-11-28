// Firmware de la Unidad (ESP32) - Grupo 4, "Buscar y guiar".
//
// Este archivo es SOLO pegamento con Arduino: mueve bytes entre los puertos y la
// logica. Todo lo que decide algo vive en lib/ y se prueba en la PC.
//
//   Serial2 (UART2) <--> RadioSim      la radio LoRa simulada por puerto serie (Wokwi)
//   Serial  (USB)   <--> DevHost       la "app BLE" y el collar simulados por texto
//   Unit::tick()                       toda la logica, una vez por vuelta del loop
//
// DOS MODOS (config.h, UNIT_REAL_HW):
//   0 (por defecto, Wokwi / PC)  RadioSim por UART2 + BleSim + consola DevHost.
//   1 (placa real, env esp32real) RadioLoRa sobre el SX1278 + BLE NimBLE; sin consola que inyecte
//                                 tramas. La logica (Unit, Ui, Supervisor) es la MISMA en los dos.
#include <Arduino.h>
#include <esp_system.h>  // esp_random()
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "hw_system.h"
#include "hw_ui.h"
#if UNIT_REAL_HW
#include "ble_nimble.h"
#include "radio_lora.h"
#include "radio_sx1278.h"
#else
#include "ble_sim.h"
#include "console.h"
#include "dev_host.h"
#include "radio_sim.h"
#endif
#include "supervisor.h"
#include "ui.h"
#include "unit.h"
#if CLOUD_SIM
#include "cloud_bridge.h"
#include "cloud_console.h"
#include "cloud_http_esp32.h"
#endif

using namespace ob;

namespace {

Unit* g_unit = nullptr;
Ui* g_ui = nullptr;
Supervisor* g_sup = nullptr;

#if UNIT_REAL_HW

uint32_t clock_ms() { return millis(); }

RadioLoRa g_radio(hw_lora_chip(), clock_ms);
BleNimBLE g_ble;

#else

class SerialConsoleOut : public IConsoleOut {
 public:
  void line(const char* text) override { Serial.println(text); }
};

RadioSim g_radio;
BleSim g_ble;
SerialConsoleOut g_console_out;
#if CLOUD_SIM
// El token del puente (un JWT) es mas largo que una linea normal de la consola.
char g_line_storage[ob::kCloudTokenMax + 16 + 1];
LineReader g_reader(g_line_storage, sizeof(g_line_storage) - 1);
#else
LineReader g_reader;
#endif
DevHost* g_host = nullptr;

#if CLOUD_SIM
HttpEsp32 g_http;
ob::CloudBridge* g_cloud = nullptr;
#endif

// Tope de trabajo por vuelta: un puerto que nunca deja de entregar no frena a la unidad.
constexpr uint8_t kMaxSerialBytesPerLoop = 64;

// Serial2 -> radio. Lo que la radio simulada no pueda guardar se pierde y se
// cuenta (RadioSim::rx_overflow), igual que haria una radio real.
void pump_radio_rx() {
  uint8_t chunk[kMaxSerialBytesPerLoop];
  size_t n = 0;
  while (n < sizeof(chunk) && Serial2.available() > 0) {
    const int b = Serial2.read();
    if (b < 0) break;
    chunk[n++] = static_cast<uint8_t>(b);
  }
  if (n > 0) g_radio.feed(chunk, n);
}

#if CLOUD_SIM
// "cloud token X | off | status". true si la linea era del puente.
bool handle_cloud_line(const char* line) {
  static CloudCmd cmd;  // lleva el token: queda en RAM, nunca se imprime
  switch (cloud_console_parse(line, &cmd)) {
    case CloudCmdKind::NotCloud:
      return false;
    case CloudCmdKind::Token:
      g_http.set_token(cmd.token);
      g_cloud->enable(true);
      memset(&cmd, 0, sizeof(cmd));  // no dejar el token duplicado en memoria
      Serial.println("nube: token cargado (solo en RAM). Puente activo.");
      break;
    case CloudCmdKind::Off:
      g_cloud->enable(false);
      g_http.set_token("");
      Serial.println("nube: puente apagado y token borrado.");
      break;
    case CloudCmdKind::Status: {
      char b[160];
      g_cloud->describe(b, sizeof(b));
      Serial.println(b);
      Serial.println(g_http.wifi_connected() ? "wifi: conectado" : "wifi: sin conexion");
      break;
    }
    case CloudCmdKind::Invalid:
      Serial.println(cmd.error);
      break;
  }
  return true;
}
#endif

// Serial (USB) -> consola de desarrollo.
void pump_console() {
  for (uint8_t i = 0; i < kMaxSerialBytesPerLoop && Serial.available() > 0; ++i) {
    const int c = Serial.read();
    if (c < 0) break;
    const LineReader::Result r = g_reader.push(static_cast<char>(c));
    if (r == LineReader::Complete) {
#if CLOUD_SIM
      if (handle_cloud_line(g_reader.line())) continue;  // "cloud ..." no es de la consola normal
      if (strlen(g_reader.line()) > kConsoleMaxLine) {   // el buffer es mas grande: el tope de siempre se aplica aca
        Serial.println("error: linea demasiado larga (descartada)");
        continue;
      }
#endif
      ConsoleCmd cmd;
      console_parse(g_reader.line(), &cmd);
      g_host->execute(cmd);
    } else if (r == LineReader::TooLong) {
      Serial.println("error: linea demasiado larga (descartada)");
    }
  }
}

// radio -> Serial2: lo que la unidad transmitio sale por el "cable".
void pump_radio_tx() {
  uint8_t frame[kMaxFrameLen];
  size_t n = 0;
  while (g_radio.take_sent(frame, sizeof(frame), &n)) {
    Serial2.write(frame, n);
    g_host->describe_sent_frame(frame, n);
  }
}

#endif  // UNIT_REAL_HW

}  // namespace

void setup() {
  Serial.begin(CONSOLE_BAUD);
  // Primero el watchdog y el registro de arranques: si algo mas adelante se cuelga, ya esta activo.
  ISystem* sys = hw_system();
  const BootRecord boot = hw_boot_record();
#if UNIT_REAL_HW
  // Un fallo aca no frena el arranque: la radio queda Failed y el Supervisor la intenta recuperar;
  // sin BLE la unidad sigue recibiendo del collar (la pantalla y el LED siguen avisando).
  if (!g_radio.begin()) Serial.println("error: la radio LoRa no inicio (se reintenta)");
  if (!g_ble.begin()) Serial.println("error: el BLE no inicio");
#else
  Serial2.begin(RADIO_SIM_BAUD, SERIAL_8N1, RADIO_SIM_RX_PIN, RADIO_SIM_TX_PIN);
#endif

  // El collar recuerda el ultimo CMD_ID y no re-ejecuta uno repetido: conviene que
  // la unidad arranque cada vez con un valor distinto.
  static Unit unit(kDevId, &g_radio, &g_ble, static_cast<uint8_t>(esp_random()));
  static Ui ui(hw_display(), hw_led(), hw_buzzer(), UI_BUZZER_ENABLED != 0);
  g_ui = &ui;
  static Supervisor sup(sys, &g_radio, boot_is_degraded(boot));
  g_sup = &sup;
  g_unit = &unit;
#if !UNIT_REAL_HW
  static DevHost host(kDevId, &g_radio, &g_ble, &unit, &g_console_out, ALLOW_COLLAR_SIM != 0);
  host.set_supervisor(&sup);
  g_host = &host;
#if CLOUD_SIM
  g_http.begin();
  static CloudBridge cloud(&g_http, &g_ble, &g_console_out, esp_random());
  g_cloud = &cloud;
#endif
#endif

  char banner[80];
  snprintf(banner, sizeof(banner), "Unidad Grupo %d lista (DEV_ID 0x%04X). Escribi help.", UNIT_GROUP_NUMBER,
           static_cast<unsigned>(kDevId));
  Serial.println(banner);
  // (en modo real tampoco hay consola: este mensaje y el de arranque son todo lo que sale por USB)

  // Diagnostico del arranque (sin datos del usuario).
  char why[100];
  snprintf(why, sizeof(why), "arranque: causa=%s reinicios_rapidos=%u ultimo_motivo=%u%s",
           reset_cause_name(hw_reset_cause()), static_cast<unsigned>(boot.rapid_restarts),
           static_cast<unsigned>(boot.last_reason), boot_is_degraded(boot) ? " MODO_DEGRADADO" : "");
  Serial.println(why);
}

void loop() {
#if !UNIT_REAL_HW
  pump_radio_rx();
  pump_console();
#endif
  const uint32_t now = millis();
  g_unit->tick(now);               // TODA la logica: enlace, puente, offline, reintentos...
#if CLOUD_SIM
  g_cloud->set_unix_time(g_http.unix_time());
  g_cloud->tick(now);              // hace de "app": sube lo que la unidad publica, baja comandos
#endif
  g_ui->update(make_ui_input(*g_unit, g_ble.connected(), now));  // pantalla, LED y buzzer
  g_sup->tick(now, g_unit->stats());  // watchdog, salud de la radio y de la memoria
#if !UNIT_REAL_HW
  g_host->print_new_notifications();
  pump_radio_tx();
#endif
}
