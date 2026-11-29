#include "console_io.h"

#include <Arduino.h>

#include "bytes.h"
#include "collar_console.h"
#include "config.h"
#include "diag.h"

#if COLLAR_RADIO == COLLAR_RADIO_CONSOLE

namespace {

RadioConsole* g_radio = nullptr;
const ob::Collar* g_collar = nullptr;
ob::ConsoleLine g_line;
uint8_t g_next_cmd_id = 1;

void print_help() {
  Serial.println(F("Comandos (la consola hace de unidad):"));
  Serial.println(F("  find <s>      FIND_ME: suena <s> segundos, 0 lo apaga (valido 0..60)"));
  Serial.println(F("  interval <s>  SET_INTERVAL: reporta cada <s> segundos (valido 5..3600)"));
  Serial.println(F("  req           REQUEST_TELEMETRY: ACK y telemetria con FW_VERSION"));
  Serial.println(F("  <trama>       bytes en hexadecimal: los recibe como si llegaran por radio"));
  Serial.println(F("  status        estado y contadores"));
}

// Arma un comando de la especificacion con el siguiente CMD_ID y lo inyecta en la radio.
void send_command(uint8_t code, uint8_t plen, uint16_t value) {
  ob::Command c;
  c.cmd_id = g_next_cmd_id++;
  c.cmd_code = code;
  c.plen = plen;
  if (plen == 1) c.params[0] = static_cast<uint8_t>(value);
  if (plen == 2) ob::wr_be16(c.params, value);

  uint8_t frame[ob::kMinFrameLen + 2];
  const size_t n = ob::encode_command(kDevId, c, frame, sizeof(frame));
  diag_received(frame, n);
  g_radio->inject(frame, n);
}

void execute(const ob::ConsoleCommand& cmd, uint32_t now_ms) {
  switch (cmd.kind) {
    case ob::ConsoleKind::Empty: break;
    case ob::ConsoleKind::Help: print_help(); break;
    case ob::ConsoleKind::Status: diag_status(*g_collar, now_ms); break;
    case ob::ConsoleKind::Find: send_command(ob::kCmdFindMe, 1, cmd.value); break;
    case ob::ConsoleKind::Interval: send_command(ob::kCmdSetInterval, 2, cmd.value); break;
    case ob::ConsoleKind::Request: send_command(ob::kCmdRequestTelemetry, 0, 0); break;
    case ob::ConsoleKind::Rx:
      diag_received(cmd.bytes, cmd.n);
      g_radio->inject(cmd.bytes, cmd.n);
      break;
    case ob::ConsoleKind::Invalid:
      Serial.println(F("error: no es un comando ni una trama en hexadecimal. Escribi help."));
      break;
  }
}

}  // namespace

void console_begin(RadioConsole* radio, const ob::Collar* collar) {
  g_radio = radio;
  g_collar = collar;
}

void console_poll(uint32_t now_ms) {
  for (uint8_t i = 0; i < 64 && Serial.available() > 0; ++i) {
    const ob::ConsoleLine::Result r = g_line.push(static_cast<char>(Serial.read()));
    if (r == ob::ConsoleLine::Complete) {
      execute(ob::collar_console_parse(g_line.text()), now_ms);
    } else if (r == ob::ConsoleLine::TooLong) {
      Serial.println(F("error: linea demasiado larga (descartada)"));
    }
  }
}

#endif
