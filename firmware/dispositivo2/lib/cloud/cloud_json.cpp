#include "cloud_json.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace ob {

namespace {

// Escritor con tope: si algo no entra, queda en "overflow" y no se escribe mas.
struct Writer {
  char* buf;
  size_t cap;
  size_t n;
  bool ok;
  void add(const char* fmt, ...) {
    if (!ok) return;
    va_list ap;
    va_start(ap, fmt);
    const int w = vsnprintf(buf + n, cap - n, fmt, ap);
    va_end(ap);
    if (w < 0 || static_cast<size_t>(w) >= cap - n) {
      ok = false;
      return;
    }
    n += static_cast<size_t>(w);
  }
};

// grados x 1e7 -> "-38.0055000" sin usar float (exacto y portable).
void add_deg(Writer* w, const char* key, int32_t e7) {
  const bool neg = e7 < 0;
  const uint32_t a = neg ? static_cast<uint32_t>(-static_cast<int64_t>(e7)) : static_cast<uint32_t>(e7);
  w->add("\"%s\":%s%lu.%07lu", key, neg ? "-" : "", static_cast<unsigned long>(a / 10000000UL),
         static_cast<unsigned long>(a % 10000000UL));
}

const char* skip_ws(const char* p) {
  while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') ++p;
  return p;
}

// Devuelve lo que sigue a  "key"  :  (o null si la clave no esta). Solo clave entre comillas
// seguida de ':' (asi "deviceId" no se confunde con "id").
const char* find_key(const char* s, const char* key) {
  char pat[32];
  if (snprintf(pat, sizeof(pat), "\"%s\"", key) >= static_cast<int>(sizeof(pat))) return nullptr;
  const size_t plen = strlen(pat);
  const char* p = s;
  while ((p = strstr(p, pat)) != nullptr) {
    const char* q = skip_ws(p + plen);
    if (*q == ':') return skip_ws(q + 1);
    ++p;
  }
  return nullptr;
}

enum class Val : uint8_t { Missing, Ok, Bad };

// Lee un entero sin signo (o true/false). Satura en 65535. Bad si es negativo o no es un numero.
Val read_uint(const char* s, const char* key, bool allow_bool, uint16_t bool_true, uint16_t* out) {
  const char* p = find_key(s, key);
  if (p == nullptr) return Val::Missing;
  if (allow_bool && strncmp(p, "true", 4) == 0) {
    *out = bool_true;
    return Val::Ok;
  }
  if (allow_bool && strncmp(p, "false", 5) == 0) {
    *out = 0;
    return Val::Ok;
  }
  if (*p < '0' || *p > '9') return Val::Bad;
  uint32_t v = 0;
  while (*p >= '0' && *p <= '9') {
    v = v * 10 + static_cast<uint32_t>(*p - '0');
    if (v > 65535) v = 65535;
    ++p;
  }
  *out = static_cast<uint16_t>(v);
  return Val::Ok;
}

}  // namespace

size_t cloud_build_report(const BleLocation* loc, const BleStatus* st, const char* fw_version, uint32_t seq,
                          uint32_t ts, char* out, size_t cap) {
  if (out == nullptr || cap == 0) return 0;
  Writer w = {out, cap, 0, true};
  w.add("{\"reports\":[{\"seq\":%lu", static_cast<unsigned long>(seq));
  if (ts != 0) w.add(",\"ts\":%lu", static_cast<unsigned long>(ts));
  w.add(",\"dps\":{");
  bool first = true;
  auto sep = [&]() {
    if (!first) w.add(",");
    first = false;
  };
  if (loc != nullptr) {
    sep();
    const char* fix = loc->fix == kBleFix3d ? "3d" : (loc->fix == kBleFix2d ? "2d" : "none");
    w.add("\"location\":{");
    add_deg(&w, "lat", loc->lat_e7);
    w.add(",");
    add_deg(&w, "lon", loc->lon_e7);
    if (loc->hdop_x100 != kBleHdopUnknown) w.add(",\"hdop\":%u.%02u", loc->hdop_x100 / 100u, loc->hdop_x100 % 100u);
    w.add(",\"fix\":\"%s\"}", fix);
  }
  if (st != nullptr) {
    if (st->battery_pct <= 100) {  // 255 = desconocido: no se informa un dato inventado
      sep();
      w.add("\"battery_pct\":%u", static_cast<unsigned>(st->battery_pct));
    }
    sep();
    w.add("\"link_rssi_dbm\":%d", static_cast<int>(st->rssi_dbm));
    sep();
    w.add("\"link_snr_db\":%d", static_cast<int>(st->snr_db));
    sep();
    w.add("\"collar_online\":%s", st->collar_online ? "true" : "false");
  }
  if (fw_version != nullptr && fw_version[0] != '\0') {
    sep();
    w.add("\"fw_version\":\"%s\"", fw_version);
  }
  w.add("}}]}");
  return w.ok ? w.n : 0;
}

size_t cloud_build_ack(bool ok, const char* detail, char* out, size_t cap) {
  if (out == nullptr || cap == 0) return 0;
  Writer w = {out, cap, 0, true};
  if (ok) {
    w.add("{\"result\":\"ok\"}");
  } else {
    w.add("{\"result\":\"error\",\"detail\":\"%s\"}", detail != nullptr ? detail : "error");
  }
  return w.ok ? w.n : 0;
}

bool cloud_id_is_safe(const char* id) {
  if (id == nullptr || id[0] == '\0') return false;
  size_t n = 0;
  for (const char* p = id; *p != '\0'; ++p, ++n) {
    const char c = *p;
    const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
                    c == '_' || c == '.' || c == ':';
    if (!ok || n + 1 >= kCloudIdMax) return false;
  }
  return true;
}

CloudParse cloud_parse_command(const char* json, CloudCommand* out) {
  if (out == nullptr) return CloudParse::Malformed;
  memset(out, 0, sizeof(*out));
  if (json == nullptr) return CloudParse::NoCommand;

  const char* p = find_key(json, "id");
  if (p == nullptr) p = find_key(json, "commandId");
  if (p == nullptr) return CloudParse::NoCommand;
  if (*p != '"') return CloudParse::Malformed;
  ++p;
  size_t n = 0;
  while (*p != '"') {
    if (*p == '\0' || *p == '\\' || n + 1 >= kCloudIdMax) return CloudParse::Malformed;
    out->id[n++] = *p++;
  }
  out->id[n] = '\0';
  if (!cloud_id_is_safe(out->id)) {
    memset(out, 0, sizeof(*out));
    return CloudParse::Malformed;
  }

  uint16_t v = 0;
  Val r = read_uint(json, "find_me", true, 10, &v);  // true = buscar 10 s (supuesto razonable)
  if (r == Val::Ok) {
    out->opcode = kBleOpFindMe;
    out->arg = v;
    return CloudParse::Command;
  }
  if (r == Val::Missing) {
    r = read_uint(json, "report_interval_s", false, 0, &v);
    if (r == Val::Ok) {
      out->opcode = kBleOpSetInterval;
      out->arg = v;
      return CloudParse::Command;
    }
  }
  return CloudParse::Unsupported;
}

}  // namespace ob
