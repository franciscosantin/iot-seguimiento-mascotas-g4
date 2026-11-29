#include "diag.h"

#include "config.h"
#include "gps.h"
#include "hw.h"

// Con RadioSim el puerto serie es la radio: ahi no se escribe ningun texto.
#if COLLAR_RADIO != COLLAR_RADIO_SERIAL

namespace {

void print_hex(uint8_t b) {
  if (b < 0x10) Serial.print('0');
  Serial.print(b, HEX);
}

// La trama sola en su linea, sin prefijo: se puede copiar entera y pegar en otra consola.
void print_bytes(const uint8_t* frame, size_t len) {
  for (size_t i = 0; i < len; ++i) {
    if (i > 0) Serial.print(' ');
    print_hex(frame[i]);
  }
  Serial.println();
}

void print_field(const __FlashStringHelper* name, uint32_t value) {
  Serial.print(name);
  Serial.print(value);
}

void print_fix(uint8_t fix) {
  Serial.print(F(" gps="));
  Serial.print(fix == 2 ? F("3D") : fix == 1 ? F("2D") : F("NO"));
}

void print_age(uint16_t age_s) {
  Serial.print(F(" edad="));
  if (age_s == ob::kFixAgeNever) {
    Serial.print(F("nunca"));
  } else {
    Serial.print(age_s);
    Serial.print('s');
  }
}

void print_battery(uint8_t pct) {
  Serial.print(F(" bat="));
  if (pct > 100) {
    Serial.print('?');
  } else {
    Serial.print(pct);
    Serial.print('%');
  }
}

void print_result(uint8_t result) {
  switch (result) {
    case ob::kAckOk: Serial.print(F("OK")); break;
    case ob::kAckUnsupported: Serial.print(F("NO_SOPORTADO")); break;
    case ob::kAckInvalidParam: Serial.print(F("PARAMETRO_INVALIDO")); break;
    default: Serial.print(F("FALLO")); break;
  }
}

// Por que el collar no atiende una trama recibida. Ok = bien formada, pero no es un comando.
void print_reason(ob::DecodeStatus st) {
  switch (st) {
    case ob::DecodeStatus::Ok: Serial.print(F("no es un comando")); break;
    case ob::DecodeStatus::BadSync: Serial.print(F("no empieza con AA 55")); break;
    case ob::DecodeStatus::BadVersion: Serial.print(F("version desconocida")); break;
    case ob::DecodeStatus::BadLength: Serial.print(F("largo incorrecto")); break;
    case ob::DecodeStatus::BadCrc: Serial.print(F("CRC incorrecto")); break;
    case ob::DecodeStatus::UnknownType: Serial.print(F("tipo desconocido")); break;
    case ob::DecodeStatus::WrongDevId: Serial.print(F("DEV_ID de otro collar")); break;
    default: Serial.print(F("contenido mal formado")); break;
  }
}

// ---- Descripcion de una trama ya validada ----
void describe(const ob::Frame& f) {
  if (f.type == ob::FrameType::Telemetry) {
    const ob::Telemetry& t = f.telemetry;
    print_field(F("telemetria seq="), t.seq);
    print_fix(t.fix());
    print_age(t.fix_age_s);
    print_battery(t.battery_pct);
    if (t.reboot()) Serial.print(F(" reinicio"));
    if (t.has_fw_version) {
      print_field(F(" fw="), t.fw_major);
      print_field(F("."), t.fw_minor);
      print_field(F("."), t.fw_patch);
    }
  } else if (f.type == ob::FrameType::Command) {
    print_field(F("comando id="), f.command.cmd_id);
    print_field(F(" codigo="), f.command.cmd_code);
    Serial.print(F(" params="));
    for (uint8_t i = 0; i < f.command.plen; ++i) print_hex(f.command.params[i]);
  } else {
    print_field(F("ack id="), f.ack.cmd_id);
    print_field(F(" codigo="), f.ack.cmd_code);
    Serial.print(F(" resultado="));
    print_result(f.ack.result);
  }
}

void print_received(const uint8_t* frame, size_t len) {
  Serial.print(F("unidad -> collar: "));
  ob::Frame f;
  const ob::DecodeStatus st = ob::decode_frame(frame, len, kDevId, &f);
  if (st == ob::DecodeStatus::Ok && f.type == ob::FrameType::Command) {
    describe(f);
  } else {
    Serial.print(F("trama descartada, motivo: "));
    print_reason(st);
  }
  Serial.println();
  print_bytes(frame, len);
}

}  // namespace

void diag_banner() {
  print_field(F("Collar Grupo "), COLLAR_GROUP_NUMBER);
  Serial.print(F(" listo. DEV_ID 0x"));
  print_hex(static_cast<uint8_t>(kDevId >> 8));
  print_hex(static_cast<uint8_t>(kDevId & 0xFF));
  print_field(F(" fw "), COLLAR_FW_MAJOR);
  print_field(F("."), COLLAR_FW_MINOR);
  print_field(F("."), COLLAR_FW_PATCH);
  Serial.println();
}

void diag_status(const ob::Collar& collar, uint32_t now_ms) {
  const ob::GpsReading gps = gps_reading();
  const ob::CollarStats& s = collar.stats();
  const bool fix = gps.has_position && gps.age_ms < ob::kFixFreshMs;

  print_field(F("estado: intervalo="), collar.interval_s());
  print_field(F("s seq="), collar.next_seq());
  print_fix(fix ? (gps.is_3d ? 2 : 1) : 0);
  const uint32_t age_s = gps.age_ms / 1000;
  print_age(gps.has_position && age_s < ob::kFixAgeNever ? static_cast<uint16_t>(age_s)
                                                         : ob::kFixAgeNever);
  print_battery(hw_battery_pct());
  print_field(F(" buscar="), collar.find_me().remaining_s(now_ms));
  print_field(F("s | tel="), s.telemetry_sent);
  print_field(F(" ack="), s.acks_sent);
  print_field(F(" cmd_ok="), s.commands_executed);
  print_field(F(" cmd_rech="), s.commands_rejected);
  print_field(F(" cmd_rep="), s.commands_repeated);
  print_field(F(" rx_desc="), s.rx_discarded);
  print_field(F(" crc_malo="), collar.stream_stats().bad_crc);
  print_field(F(" tx_fall="), s.tx_failed);
  print_field(F(" radio_recup="), s.radio_recoveries);
  Serial.println();
}

void diag_sent(const uint8_t* frame, size_t len) {
  Serial.print(F("collar -> unidad: "));
  ob::Frame f;
  if (ob::decode_frame(frame, len, kDevId, &f) == ob::DecodeStatus::Ok) describe(f);
  Serial.println();
  print_bytes(frame, len);
}

// Busca las tramas igual que el collar; si no hay ninguna, explica por que con la linea entera.
void diag_received(const uint8_t* bytes, size_t len) {
  ob::FrameStream stream;
  uint8_t frame[ob::kMaxFrameLen];
  size_t n = 0;
  bool found = false;
  for (size_t i = 0; i < len; ++i) {
    stream.push(bytes[i]);
    while (stream.next(frame, &n)) {
      found = true;
      print_received(frame, n);
    }
  }
  if (!found) print_received(bytes, len);
}

#endif
