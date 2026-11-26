#include "ui_model.h"

#include <stdio.h>
#include <string.h>

namespace ob {

bool UiScreen::operator==(const UiScreen& o) const { return memcmp(line, o.line, sizeof(line)) == 0; }

Freshness ui_freshness(const UiInput& in) {
  if (!in.has_data || in.data_age_s == kSecondsUnknown) return Freshness::Unknown;
  if (in.data_age_s >= in.offline_timeout_s) return Freshness::Stale;
  if (in.data_age_s >= in.offline_timeout_s / 2) return Freshness::Aging;
  return Freshness::Fresh;
}

size_t ui_format_age(uint32_t s, char* out, size_t cap) {
  if (out == nullptr || cap == 0) return 0;
  int n;
  if (s < 60) n = snprintf(out, cap, "%lu s", static_cast<unsigned long>(s));
  else if (s < 3600) n = snprintf(out, cap, "%lu min", static_cast<unsigned long>(s / 60));
  else if (s < 86400) n = snprintf(out, cap, "%lu h", static_cast<unsigned long>(s / 3600));
  else n = snprintf(out, cap, ">1 d");
  if (n < 0) { out[0] = '\0'; return 0; }
  return (static_cast<size_t>(n) < cap) ? static_cast<size_t>(n) : cap - 1;
}

namespace {

// Copia `text` a la fila: recorta a 21 columnas y rellena con espacios (asi una
// fila mas corta tapa por completo a la anterior en el display).
void set_line(UiScreen* s, uint8_t row, const char* text) {
  char* dst = s->line[row];
  size_t i = 0;
  for (; i < kUiCols && text[i] != '\0'; ++i) {
    const char c = text[i];
    dst[i] = (c >= 32 && c < 127) ? c : '?';  // solo ASCII imprimible: la fuente no tiene mas
  }
  for (; i < kUiCols; ++i) dst[i] = ' ';
  dst[kUiCols] = '\0';
}

const char* freshness_word(Freshness f) {
  switch (f) {
    case Freshness::Fresh: return "RECIENTE";
    case Freshness::Aging: return "VIEJA";
    case Freshness::Stale: return "MUY VIEJA";
    case Freshness::Unknown: break;
  }
  return "";
}

const char* command_name(uint8_t opcode) {
  switch (opcode) {
    case kBleOpFindMe: return "Buscar";
    case kBleOpSetInterval: return "Interv";
    default: return "Orden";
  }
}

const char* result_word(uint8_t result) {
  switch (result) {
    case kBleResultOk: return "CONFIRMADA";
    case kBleResultBusy: return "OCUPADA";
    case kBleResultUnsupported: return "RECHAZADA";
    case kBleResultNoResponse: return "SIN RESPUESTA";
    default: return "ERROR";
  }
}

}  // namespace

void ui_render(const UiInput& in, UiScreen* out) {
  char buf[48];

  // Fila 0: estado del collar.
  const char* state = in.collar_online ? "ONLINE" : (in.has_data ? "OFFLINE" : "SIN DATOS");
  snprintf(buf, sizeof(buf), "COLLAR %s", state);
  set_line(out, 0, buf);

  // Fila 1: antiguedad de la posicion y que tan confiable es esa antiguedad.
  const Freshness f = ui_freshness(in);
  if (f == Freshness::Unknown) {
    set_line(out, 1, "Pos: sin datos");
  } else {
    char age[16];
    ui_format_age(in.data_age_s, age, sizeof(age));
    snprintf(buf, sizeof(buf), "Pos: %s %s", age, freshness_word(f));
    set_line(out, 1, buf);
  }

  // Fila 2: GPS, bateria, senal.
  const char* fix = in.fix == 2 ? "3D" : (in.fix == 1 ? "2D" : "NO");
  char bat[8];
  if (in.battery_pct <= 100) snprintf(bat, sizeof(bat), "%u%%", static_cast<unsigned>(in.battery_pct));
  else snprintf(bat, sizeof(bat), "--");
  if (in.has_data) snprintf(buf, sizeof(buf), "GPS:%s Bat:%s %ddBm", fix, bat, static_cast<int>(in.rssi_dbm));
  else snprintf(buf, sizeof(buf), "GPS:-- Bat:-- ---dBm");
  set_line(out, 2, buf);

  // Fila 3: ultima orden. Pendiente se ve siempre; una terminada se borra a los 10 s.
  const LastCommand& c = in.cmd;
  if (c.phase == CmdPhase::Pending) {
    snprintf(buf, sizeof(buf), "%s: enviando...", command_name(c.opcode));
  } else if (c.phase == CmdPhase::Done && (in.now_ms - c.changed_ms) < kUiCommandResultShowMs) {
    snprintf(buf, sizeof(buf), "%s: %s", command_name(c.opcode), result_word(c.result));
  } else {
    snprintf(buf, sizeof(buf), "Orden: -");
  }
  set_line(out, 3, buf);

  // Fila 4: la app.
  set_line(out, 4, in.ble_connected ? "App: conectada" : "App: sin conexion");
}

LedPattern ui_led_pattern(const UiInput& in) {
  if (!in.collar_online) return LedPattern::FastBlink;
  if (ui_freshness(in) == Freshness::Fresh && in.fix != 0) return LedPattern::Solid;
  return LedPattern::SlowBlink;
}

bool ui_led_level(LedPattern p, uint32_t now_ms) {
  switch (p) {
    case LedPattern::Solid: return true;
    case LedPattern::SlowBlink: return ((now_ms / 500u) % 2u) == 0;  // 1 Hz
    case LedPattern::FastBlink: return ((now_ms / 125u) % 2u) == 0;  // 4 Hz
  }
  return false;
}

SoundPattern ui_sound_pattern(SoundEvent e) {
  SoundPattern p;
  memset(&p, 0, sizeof(p));
  switch (e) {
    case SoundEvent::None: break;
    case SoundEvent::CommandOk: p.step[0] = {120, 0}; p.steps = 1; break;
    case SoundEvent::CommandFailed:
      p.step[0] = {120, 120}; p.step[1] = {120, 120}; p.step[2] = {120, 0}; p.steps = 3; break;
    case SoundEvent::CollarOffline: p.step[0] = {500, 0}; p.steps = 1; break;
    case SoundEvent::CollarOnline: p.step[0] = {100, 100}; p.step[1] = {100, 0}; p.steps = 2; break;
  }
  return p;
}

}  // namespace ob
