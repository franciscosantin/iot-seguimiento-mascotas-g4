#include "console.h"

#include <stdio.h>
#include <string.h>

namespace ob {

namespace {

bool is_space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

const char* skip_ws(const char* p) {
  while (*p != '\0' && is_space(*p)) ++p;
  return p;
}

// ¿La palabra en *p es exactamente `w`? (seguida de espacio o fin). Avanza *p.
bool take_word(const char** p, const char* w) {
  const size_t n = strlen(w);
  if (strncmp(*p, w, n) != 0) return false;
  const char c = (*p)[n];
  if (c != '\0' && !is_space(c)) return false;
  *p += n;
  return true;
}

// Entero decimal sin signo, 0..max, seguido de espacio o fin. Sin desbordes.
bool take_uint(const char** p, uint32_t max, uint32_t* out) {
  const char* q = skip_ws(*p);
  if (*q < '0' || *q > '9') return false;
  uint32_t v = 0;
  while (*q >= '0' && *q <= '9') {
    v = v * 10u + static_cast<uint32_t>(*q - '0');
    if (v > max) return false;  // corta antes de que pueda desbordar
    ++q;
  }
  if (*q != '\0' && !is_space(*q)) return false;
  *out = v;
  *p = q;
  return true;
}

bool at_end(const char* p) { return *skip_ws(p) == '\0'; }

int hex_val(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

ConsoleKind invalid(ConsoleCmd* out, const char* why) {
  out->kind = ConsoleKind::Invalid;
  out->error = why;
  return out->kind;
}

// Imprime grados x 10^7 como "-34.6037220" sin usar float ni %lld.
size_t put_degrees(char* buf, size_t cap, int32_t e7) {
  const bool neg = e7 < 0;
  const int64_t wide = neg ? -static_cast<int64_t>(e7) : static_cast<int64_t>(e7);
  const uint32_t mag = static_cast<uint32_t>(wide);  // cabe: |int32| <= 2^31
  return static_cast<size_t>(snprintf(buf, cap, "%s%lu.%07lu", neg ? "-" : "",
                                      static_cast<unsigned long>(mag / 10000000u),
                                      static_cast<unsigned long>(mag % 10000000u)));
}

// snprintf devuelve el largo que HABRIA escrito; se acota al que realmente cabe.
size_t clamp(int written, size_t cap) {
  if (written < 0 || cap == 0) return 0;
  return (static_cast<size_t>(written) >= cap) ? cap - 1 : static_cast<size_t>(written);
}

}  // namespace

ConsoleKind console_parse(const char* line, ConsoleCmd* out) {
  memset(out, 0, sizeof(*out));
  out->kind = ConsoleKind::None;
  out->error = nullptr;
  if (line == nullptr) return invalid(out, "linea nula");

  const char* p = skip_ws(line);
  if (*p == '\0') return ConsoleKind::None;

  if (take_word(&p, "help")) {
    out->kind = ConsoleKind::Help;
  } else if (take_word(&p, "status")) {
    out->kind = ConsoleKind::Status;
  } else if (take_word(&p, "connect")) {
    out->kind = ConsoleKind::Connect;
  } else if (take_word(&p, "disconnect")) {
    out->kind = ConsoleKind::Disconnect;
  } else if (take_word(&p, "find")) {
    if (!take_uint(&p, 65535, &out->n[0])) return invalid(out, "uso: find <segundos>");
    out->kind = ConsoleKind::FindMe;
  } else if (take_word(&p, "interval")) {
    if (!take_uint(&p, 65535, &out->n[0])) return invalid(out, "uso: interval <segundos>");
    out->kind = ConsoleKind::SetInterval;
  } else if (take_word(&p, "cmd")) {
    if (!take_uint(&p, 65535, &out->n[0]) || !take_uint(&p, 255, &out->n[1]) ||
        !take_uint(&p, 65535, &out->n[2]))
      return invalid(out, "uso: cmd <id 0-65535> <opcode 0-255> <arg 0-65535>");
    out->kind = ConsoleKind::RawCommand;
  } else if (take_word(&p, "tel")) {
    if (!take_uint(&p, 65535, &out->n[0]) || !take_uint(&p, 2, &out->n[1]) ||
        !take_uint(&p, 255, &out->n[2]))
      return invalid(out, "uso: tel <seq 0-65535> <fix 0-2> <bateria 0-100 o 255>");
    if (out->n[2] > 100 && out->n[2] != 255) return invalid(out, "bateria: 0-100 o 255");
    out->kind = ConsoleKind::CollarTelemetry;
  } else if (take_word(&p, "reboot")) {
    if (!take_uint(&p, 65535, &out->n[0])) return invalid(out, "uso: reboot <seq 0-65535>");
    out->kind = ConsoleKind::CollarReboot;
  } else if (take_word(&p, "ack")) {
    if (!take_uint(&p, 255, &out->n[0]) || !take_uint(&p, 255, &out->n[1]) ||
        !take_uint(&p, 255, &out->n[2]))
      return invalid(out, "uso: ack <cmd_id 0-255> <cmd_code 0-255> <result 0-255>");
    out->kind = ConsoleKind::CollarAck;
  } else if (take_word(&p, "rx")) {
    // Bytes en hexadecimal, con o sin espacios: "AA 55 01 ..." o "AA5501...".
    size_t n = 0;
    int pending = -1;
    for (; *p != '\0'; ++p) {
      if (is_space(*p)) {
        if (pending >= 0) return invalid(out, "rx: cada byte son 2 digitos hex");
        continue;
      }
      const int v = hex_val(*p);
      if (v < 0) return invalid(out, "rx: solo digitos hexadecimales");
      if (pending < 0) {
        pending = v;
      } else {
        if (n >= kMaxFrameLen) return invalid(out, "rx: maximo 64 bytes");
        out->bytes[n++] = static_cast<uint8_t>((pending << 4) | v);
        pending = -1;
      }
    }
    if (pending >= 0) return invalid(out, "rx: cantidad impar de digitos hex");
    if (n == 0) return invalid(out, "uso: rx <bytes en hex>");
    out->len = n;
    out->kind = ConsoleKind::RawFrame;
    return out->kind;
  } else {
    return invalid(out, "comando desconocido (escribi help)");
  }

  if (!at_end(p)) return invalid(out, "sobran argumentos");
  return out->kind;
}

// ---------------------------------------------------------------------------
size_t console_format_location(const uint8_t bytes[kBleLocationLen], char* buf, size_t cap) {
  if (cap == 0) return 0;
  BleLocation l;
  if (!ble_decode_location(bytes, kBleLocationLen, &l)) {
    return clamp(snprintf(buf, cap, "LOCATION (invalida)"), cap);
  }
  const char* fix = (l.fix == kBleFixNone) ? "sin fix" : (l.fix == kBleFix2d ? "2d" : (l.fix == kBleFix3d ? "3d" : "?"));
  char lat[24], lon[24], hdop[12];
  put_degrees(lat, sizeof(lat), l.lat_e7);
  put_degrees(lon, sizeof(lon), l.lon_e7);
  if (l.hdop_x100 == kBleHdopUnknown) {
    snprintf(hdop, sizeof(hdop), "?");
  } else {
    snprintf(hdop, sizeof(hdop), "%u.%02u", static_cast<unsigned>(l.hdop_x100 / 100),
             static_cast<unsigned>(l.hdop_x100 % 100));
  }
  if (l.fix == kBleFixNone) {
    return clamp(snprintf(buf, cap, "LOCATION fix=%s (la app no dibuja posicion)", fix), cap);
  }
  return clamp(snprintf(buf, cap, "LOCATION lat=%s lon=%s fix=%s hdop=%s", lat, lon, fix, hdop), cap);
}

size_t console_format_status(const uint8_t bytes[kBleStatusLen], char* buf, size_t cap) {
  if (cap == 0) return 0;
  BleStatus s;
  if (!ble_decode_status(bytes, kBleStatusLen, &s)) {
    return clamp(snprintf(buf, cap, "STATUS (invalido)"), cap);
  }
  char bat[8], age[16];
  if (s.battery_pct == kBleBatteryUnknown) {
    snprintf(bat, sizeof(bat), "?");
  } else {
    snprintf(bat, sizeof(bat), "%u%%", static_cast<unsigned>(s.battery_pct));
  }
  if (s.age_s == kBleAgeMax) {
    snprintf(age, sizeof(age), "desconocida");
  } else {
    snprintf(age, sizeof(age), "%us", static_cast<unsigned>(s.age_s));
  }
  return clamp(snprintf(buf, cap, "STATUS bateria=%s rssi=%ddBm snr=%ddB collar=%s seq=%u antiguedad=%s", bat,
                        static_cast<int>(s.rssi_dbm), static_cast<int>(s.snr_db),
                        s.collar_online ? "ONLINE" : "OFFLINE", static_cast<unsigned>(s.seq), age),
               cap);
}

size_t console_format_ack(const uint8_t bytes[kBleAckLen], char* buf, size_t cap) {
  if (cap == 0) return 0;
  const uint16_t id = static_cast<uint16_t>(bytes[0] | (bytes[1] << 8));
  const uint8_t r = bytes[2];
  const char* txt = "desconocido";
  if (r == kBleResultOk) txt = "OK (confirmado por el collar)";
  else if (r == kBleResultBusy) txt = "OCUPADO";
  else if (r == kBleResultUnsupported) txt = "NO SOPORTADO";
  else if (r == kBleResultNoResponse) txt = "SIN RESPUESTA del collar";
  return clamp(snprintf(buf, cap, "COMMAND_ACK id=%u resultado=%u %s", static_cast<unsigned>(id),
                        static_cast<unsigned>(r), txt),
               cap);
}

const char* console_help_text() {
  return "Comandos (la app BLE y el collar se simulan por texto):\n"
         "  connect | disconnect       la app se conecta / desconecta\n"
         "  find <seg>                 la app pide hacer sonar el collar (0 = parar)\n"
         "  interval <seg>             la app cambia el intervalo de reporte\n"
         "  cmd <id> <opcode> <arg>    escritura COMMAND cruda (para probar entradas invalidas)\n"
         "  status                     resumen del estado interno\n"
         "Collar simulado (solo desarrollo):\n"
         "  tel <seq> <fix 0-2> <bat>  el collar manda telemetria\n"
         "  reboot <seq>               el collar se reinicio (con FW_VERSION 1.0.0)\n"
         "  ack <id> <code> <result>   el collar confirma un comando\n"
         "  rx <bytes hex>             bytes crudos por la radio (para probar tramas invalidas)\n";
}

// ---------------------------------------------------------------------------
LineReader::Result LineReader::push(char c) {
  if (ready_) {  // la linea anterior ya fue entregada: empezar de nuevo
    n_ = 0;
    buf_[0] = '\0';
    ready_ = false;
  }
  if (c == '\0') return Pending;
  if (c == '\r' || c == '\n') {
    if (overflow_) {
      overflow_ = false;
      n_ = 0;
      buf_[0] = '\0';
      return TooLong;
    }
    if (n_ == 0) return Pending;  // linea vacia o segundo caracter de "\r\n"
    buf_[n_] = '\0';
    ready_ = true;
    return Complete;
  }
  if (overflow_) return Pending;  // ya se paso: se descarta hasta el fin de linea
  if (n_ >= kConsoleMaxLine) {
    overflow_ = true;
    return Pending;
  }
  buf_[n_++] = c;
  buf_[n_] = '\0';
  return Pending;
}

// ---------------------------------------------------------------------------
size_t dev_collar_telemetry(uint16_t dev_id, uint16_t seq, uint8_t fix, uint8_t battery, bool reboot,
                            uint8_t* out, size_t cap) {
  if (fix > 2) return 0;
  Telemetry t;
  memset(&t, 0, sizeof(t));
  t.seq = seq;
  t.flags = static_cast<uint8_t>(fix | kFlagContinuousListen | (reboot ? kFlagReboot : 0));
  t.battery_pct = battery;
  if (fix == 0) {
    t.fix_age_s = kFixAgeNever;  // sin fix: coordenadas en 0
  } else {
    t.lat_e6 = -34603722;  // Buenos Aires (el mismo punto de los vectores oficiales)
    t.lon_e6 = -58381592;
    t.fix_age_s = 2;
  }
  // Como el collar real, informa su version solo al reiniciarse. Sin reinicio la
  // trama es identica al vector oficial, y la unidad le pide REQUEST_TELEMETRY.
  if (reboot) {
    t.has_fw_version = true;
    t.fw_major = 1;
  }
  return encode_telemetry(dev_id, t, out, cap);
}

size_t dev_collar_ack(uint16_t dev_id, uint8_t cmd_id, uint8_t cmd_code, uint8_t result, uint8_t* out,
                      size_t cap) {
  const Ack a = {cmd_id, cmd_code, result};
  return encode_ack(dev_id, a, out, cap);
}

}  // namespace ob
