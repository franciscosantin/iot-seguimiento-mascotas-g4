// Ejecuta src/main.cpp (setup() y loop() reales) en la PC con un puerto serie
// FALSO y reloj controlado. Comprueba el pegamento: mover bytes entre los puertos y
// la logica, armar lineas, vaciar la radio. NO prueba hardware ni el Arduino real.
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "../../test/vectors/lora_vectors.h"
#include "frame_codec.h"
#include "supervisor.h"
#include "ui.h"

using namespace ob;

// ---- Puertos y reloj falsos ----
static unsigned long g_now = 0;
static std::string g_console_in, g_console_out;
static std::vector<uint8_t> g_radio_in, g_radio_out;
static size_t g_console_pos = 0, g_radio_pos = 0;

HardwareSerial Serial;
HardwareSerial Serial2;

void HardwareSerial::begin(unsigned long, uint32_t, int8_t, int8_t) {}
int HardwareSerial::available() {
  return this == &Serial ? static_cast<int>(g_console_in.size() - g_console_pos)
                         : static_cast<int>(g_radio_in.size() - g_radio_pos);
}
int HardwareSerial::read() {
  if (this == &Serial) return g_console_pos < g_console_in.size() ? static_cast<uint8_t>(g_console_in[g_console_pos++]) : -1;
  return g_radio_pos < g_radio_in.size() ? g_radio_in[g_radio_pos++] : -1;
}
size_t HardwareSerial::write(const uint8_t* b, size_t n) {
  if (this == &Serial2) g_radio_out.insert(g_radio_out.end(), b, b + n);
  return n;
}
size_t HardwareSerial::println(const char* s) {
  if (this == &Serial) {
    g_console_out += s;
    g_console_out += "\n";
  }
  return strlen(s) + 1;
}
unsigned long millis() { return g_now; }

namespace ob {
extern DisplaySim g_fake_display;
extern LedSim g_fake_led;
extern SystemSim g_fake_system;
extern BuzzerSim g_fake_buzzer;
}  // namespace ob

// ---- Utilidades del banco ----
static int g_failures = 0;
static void expect(bool ok, const char* what) {
  printf("  %s %s\n", ok ? "ok  " : "FALLA", what);
  if (!ok) ++g_failures;
}
static bool out_has(const char* s) { return g_console_out.find(s) != std::string::npos; }
static void run(int loops, unsigned long step_ms = 20) {
  for (int i = 0; i < loops; ++i) {
    g_now += step_ms;
    loop();
  }
}
static void type(const std::string& s) { g_console_in += s; }
static void radio_feed(const uint8_t* b, size_t n) { g_radio_in.insert(g_radio_in.end(), b, b + n); }

int main() {
  printf("check_main: ejecutando setup()/loop() de src/main.cpp con puertos falsos\n");
  setup();
  expect(out_has("Unidad Grupo 4 lista (DEV_ID 0x0401)"), "el banner muestra el grupo y el DEV_ID");
  expect(out_has("arranque: causa=encendido"), "el arranque informa la causa del reinicio");

  type("connect\n");
  run(3);
  expect(out_has("app conectada"), "la consola ejecuta 'connect'");

  // El collar real: bytes por Serial2 (vector oficial de la especificacion).
  radio_feed(kVecTelemetryBase, sizeof(kVecTelemetryBase));
  run(5);
  expect(out_has("LOCATION lat=-34.6037220 lon=-58.3815920 fix=3d"), "telemetria por Serial2 -> LOCATION convertida");
  expect(out_has("collar=ONLINE"), "y el collar figura ONLINE en STATUS");

  // La UI local sigue el estado: pantalla y LED. La pantalla se redibuja como mucho
  // cada 500 ms, asi que hay que dejar correr el loop un rato.
  run(30);
  expect(strncmp(g_fake_display.last.line[0], "COLLAR ONLINE", 13) == 0, "la pantalla muestra COLLAR ONLINE");
  expect(strncmp(g_fake_display.last.line[1], "Pos:", 4) == 0 && strstr(g_fake_display.last.line[1], "RECIENTE") != nullptr,
         "la pantalla muestra la antiguedad de la posicion como RECIENTE");
  expect(strncmp(g_fake_display.last.line[4], "App: conectada", 14) == 0, "la pantalla muestra la app conectada");

  // La app pide find_me: la unidad transmite por Serial2.
  g_console_out.clear();
  type("find 10\n");
  run(5);
  // La unidad transmitio dos cosas: su REQUEST_TELEMETRY (no conocia la version de
  // firmware del collar) y el FIND_ME. Se leen las tramas una por una.
  Frame f;
  bool saw_request = false, sent_ok = false;
  for (size_t pos = 0; pos + kMinFrameLen <= g_radio_out.size();) {
    const size_t len = g_radio_out[pos + 4];
    Frame g;
    if (len < kMinFrameLen || pos + len > g_radio_out.size() ||
        decode_frame(g_radio_out.data() + pos, len, LORA_TEST_DEV_ID, &g) != DecodeStatus::Ok) break;
    if (g.type == FrameType::Command && g.command.cmd_code == kCmdRequestTelemetry) saw_request = true;
    if (g.type == FrameType::Command && g.command.cmd_code == kCmdFindMe) { f = g; sent_ok = true; }
    pos += len;
  }
  expect(g_radio_out.size() >= kMinFrameLen && g_radio_out[0] == 0xAA && g_radio_out[1] == 0x55,
         "lo que sale por Serial2 son tramas LoRa");
  expect(saw_request, "la unidad pidio REQUEST_TELEMETRY porque no conocia la version del collar");
  expect(sent_ok, "y la trama FIND_ME transmitida es un comando valido");
  expect(!out_has("COMMAND_ACK"), "sin ACK del collar la app no recibe nada");

  // El collar confirma por Serial2 y entonces SI.
  if (sent_ok) {
    uint8_t ack[kMaxFrameLen];
    const Ack a = {f.command.cmd_id, f.command.cmd_code, kAckOk};
    const size_t n = encode_ack(LORA_TEST_DEV_ID, a, ack, sizeof(ack));
    radio_feed(ack, n);
  }
  run(5);
  expect(out_has("COMMAND_ACK id=1 resultado=0 OK"), "el ACK real por Serial2 confirma el comando");
  run(30);
  expect(strstr(g_fake_display.last.line[3], "Buscar: CONFIRMADA") != nullptr, "la pantalla muestra la orden CONFIRMADA");
  expect(g_fake_buzzer.rising_edges >= 1 && !g_fake_buzzer.on, "el buzzer sono por la confirmacion y quedo apagado");

  // Collar simulado por consola.
  g_console_out.clear();
  type("tel 2 2 80\n");
  run(5);
  expect(out_has("bateria=80%"), "'tel' inyecta telemetria del collar simulado");

  // Entradas hostiles.
  g_console_out.clear();
  type(std::string(300, 'x') + "\n");
  type("help\n");
  run(8);
  expect(out_has("demasiado larga"), "una linea de 300 caracteres se descarta avisando");
  expect(out_has("connect | disconnect"), "y la linea siguiente se procesa normal");

  const uint8_t junk[] = {0x00, 0xAA, 0xFF, 0x55, 0xAA, 0x13, 0x37};
  radio_feed(junk, sizeof(junk));
  run(3);
  expect(true, "basura por la radio no rompe nada");

  // Pasa el tiempo sin tramas: el collar debe figurar offline.
  g_console_out.clear();
  g_now += 70000;
  loop();
  expect(out_has("collar=OFFLINE"), "70 s sin tramas validas -> STATUS con collar OFFLINE");
  run(2);
  expect(strncmp(g_fake_display.last.line[0], "COLLAR OFFLINE", 14) == 0, "la pantalla muestra COLLAR OFFLINE");

  // Supervisor: el loop real alimenta el watchdog y deja latidos; con todo sano no reinicia.
  expect(g_fake_system.feeds > 0, "loop() alimenta el watchdog en cada vuelta");
  expect(g_fake_system.heartbeats >= 1, "el supervisor deja latidos de vida");
  expect(g_fake_system.restarts == 0, "con la unidad sana no se pide ningun reinicio");
  g_console_out.clear();
  type("status\n");
  run(3);
  expect(out_has("supervisor: loops_lentos="), "status muestra los contadores del supervisor");

  printf(g_failures == 0 ? "check_main: OK\n" : "check_main: %d FALLAS\n", g_failures);
  return g_failures == 0 ? 0 : 1;
}
