// Runner nativo del harness punta a punta. Sin Unity, sin Arduino, sin red.
// Cada escenario imprime hechos deterministas y termina con OK o con un conteo de fallos.
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif

#include <fstream>
#include <string>
#include <vector>

#include "fake_cloud.h"
#include "world.h"
#ifdef USE_REAL_CLOUD
#include "real_cloud.h"
#endif

using namespace ob;
using namespace ob::native_e2e;

namespace ob {
namespace native_e2e {
int g_contract_violations = 0;
bool g_inject_bad_request = false;
uint32_t g_unix_time = 1762776000;
}  // namespace native_e2e
}  // namespace ob

namespace {
#ifdef USE_REAL_CLOUD
using CloudHttp = RealCloud;
#else
using CloudHttp = FakeCloud;
#endif
}  // namespace

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    printf("FAIL %s\n", what);
    ++failures;
  }
}

// ---- Evidencia: un JSON compacto por escenario, sin reloj de pared ni rutas ----
struct EvidenceHttp {
  HttpMethod method;
  std::string path;
  std::string body;
  uint32_t at_ms;
  int status;
};

struct Evidence {
  std::string scenario;
  bool ok = false;
  uint32_t simulated_ms = 0;
  uint32_t radio_tx_ok = 0;
  uint32_t radio_tx_failed = 0;
  uint32_t rx_frames = 0;
  uint32_t rx_rejected = 0;
  uint32_t ble_ack_notifies = 0;
  uint32_t telemetry_sent = 0;
  uint32_t acks_sent = 0;
  uint32_t commands_executed = 0;
  uint32_t commands_repeated = 0;
  uint32_t find_me_active = 0;
  uint32_t reports_ok = 0;
  uint32_t reports_rejected = 0;
  uint32_t http_failures = 0;
  uint32_t cmds_received = 0;
  uint32_t cmds_acked = 0;
  uint32_t contract_violations = 0;
  std::vector<EvidenceHttp> http;
};

Evidence g_evidence;

void capture_evidence(World& w, const FakeCloud* http, const CloudBridge* bridge) {
  // RealCloud hereda de FakeCloud: la evidencia se captura igual en ambos modos.
  const CollarStats& cs = w.collar->stats();
  const UnitStats& us = w.unit->stats();

  g_evidence.simulated_ms = w.now;
  g_evidence.radio_tx_ok = us.radio_tx_ok;
  g_evidence.radio_tx_failed = us.radio_tx_failed;
  g_evidence.rx_frames = us.rx_frames;
  g_evidence.rx_rejected = us.rx_rejected;
  g_evidence.ble_ack_notifies = w.app.ack_notifies();
  g_evidence.telemetry_sent = cs.telemetry_sent;
  g_evidence.acks_sent = cs.acks_sent;
  g_evidence.commands_executed = cs.commands_executed;
  g_evidence.commands_repeated = cs.commands_repeated;
  g_evidence.find_me_active = w.collar->find_me().active() ? 1u : 0u;
  g_evidence.contract_violations = static_cast<uint32_t>(g_contract_violations);

  if (bridge != nullptr) {
    const CloudStats& bs = bridge->stats();
    g_evidence.reports_ok = bs.reports_ok;
    g_evidence.reports_rejected = bs.reports_rejected;
    g_evidence.http_failures = bs.http_failures;
    g_evidence.cmds_received = bs.cmds_received;
    g_evidence.cmds_acked = bs.cmds_acked;
  }

  g_evidence.http.clear();
  if (http != nullptr) {
    for (size_t i = 0; i < http->calls.size(); ++i) {
      const HttpCall& c = http->calls[i];
      EvidenceHttp e = {c.method, c.path, c.body, c.at_ms, c.status};
      g_evidence.http.push_back(e);
    }
  }
}

std::string json_escape(const std::string& s) {
  std::string out;
  for (size_t i = 0; i < s.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if (c < 0x20) {
          char b[8];
          snprintf(b, sizeof(b), "\\u%04x", static_cast<unsigned>(c));
          out += b;
        } else {
          out += static_cast<char>(c);
        }
    }
  }
  return out;
}

const char* method_name(HttpMethod m) { return m == HttpMethod::Get ? "GET" : "POST"; }

void append_number(std::string* out, const char* key, uint32_t value) {
  char b[64];
  snprintf(b, sizeof(b), "\"%s\":%lu", key, static_cast<unsigned long>(value));
  *out += b;
}

std::string evidence_json(const Evidence& e) {
  std::string s = "{";
  s += "\"scenario\":\"" + json_escape(e.scenario) + "\",";
  s += std::string("\"result\":\"") + (e.ok ? "ok" : "fail") + "\",";
  append_number(&s, "simulated_ms", e.simulated_ms);

  s += ",\"frames\":{";
  append_number(&s, "radio_tx_ok", e.radio_tx_ok);
  s += ",";
  append_number(&s, "radio_tx_failed", e.radio_tx_failed);
  s += ",";
  append_number(&s, "rx_frames", e.rx_frames);
  s += ",";
  append_number(&s, "rx_rejected", e.rx_rejected);
  s += ",";
  append_number(&s, "ble_ack_notifies", e.ble_ack_notifies);
  s += "}";

  s += ",\"collar\":{";
  append_number(&s, "telemetry_sent", e.telemetry_sent);
  s += ",";
  append_number(&s, "acks_sent", e.acks_sent);
  s += ",";
  append_number(&s, "commands_executed", e.commands_executed);
  s += ",";
  append_number(&s, "commands_repeated", e.commands_repeated);
  s += ",";
  append_number(&s, "find_me_active", e.find_me_active);
  s += "}";

  s += ",\"cloud\":{";
  append_number(&s, "reports_ok", e.reports_ok);
  s += ",";
  append_number(&s, "reports_rejected", e.reports_rejected);
  s += ",";
  append_number(&s, "http_failures", e.http_failures);
  s += ",";
  append_number(&s, "cmds_received", e.cmds_received);
  s += ",";
  append_number(&s, "cmds_acked", e.cmds_acked);
  s += "}";

  s += ",";
  append_number(&s, "contract_violations", e.contract_violations);
  s += ",\"http\":[";
  for (size_t i = 0; i < e.http.size(); ++i) {
    if (i != 0) s += ",";
    const EvidenceHttp& c = e.http[i];
    s += "{\"method\":\"" + std::string(method_name(c.method)) + "\",\"path\":\"";
    s += json_escape(c.path) + "\",\"at_ms\":";
    char b[32];
    snprintf(b, sizeof(b), "%lu", static_cast<unsigned long>(c.at_ms));
    s += b;
    s += ",\"status\":";
    snprintf(b, sizeof(b), "%d", c.status);
    s += b;
    s += ",\"body\":\"" + json_escape(c.body) + "\"}";
  }
  s += "]}";
  return s;
}

bool write_evidence(const std::string& dir, const std::string& scenario) {
#ifdef _WIN32
  if (_mkdir(dir.c_str()) != 0 && errno != EEXIST) return false;
#else
  if (mkdir(dir.c_str(), 0777) != 0 && errno != EEXIST) return false;
#endif
  const std::string path = dir + "/" + scenario + ".json";
  std::ofstream f(path.c_str(), std::ios::out | std::ios::trunc);
  if (!f) return false;
  f << evidence_json(g_evidence) << "\n";
  return f.good();
}

bool json_u32(const std::string& s, const char* key, unsigned* out) {
  char needle[32];
  snprintf(needle, sizeof(needle), "\"%s\":", key);
  const size_t p = s.find(needle);
  if (p == std::string::npos) return false;
  const size_t first = p + strlen(needle);
  if (first >= s.size() || s[first] < '0' || s[first] > '9') return false;
  *out = static_cast<unsigned>(strtoul(s.c_str() + first, nullptr, 10));
  return true;
}

// Armado comun de los escenarios de comandos: el mismo BleSim para Unit y CloudBridge.
struct CloudRig {
  World w;
  CloudHttp http;
  FakeOut out;
  CloudBridge bridge;

  CloudRig() : bridge(&http, &w.app, &out, 0x1234) {
    srand(2024);
    bridge.set_unix_time(g_unix_time);
    bridge.enable(true);
    w.bridge = &bridge;
  }

  void step(uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += 10) {
      http.clock_ms = w.now + 10;  // World::run(10) avanza el reloj antes de tickear
      w.run(10);
    }
  }

  const HttpCall* ack_call(size_t n = 0) const {
    const char* prefix = "/v1/bridge/commands/";
    for (size_t i = 0; i < http.calls.size(); ++i)
      if (http.calls[i].path.compare(0, strlen(prefix), prefix) == 0 && n-- == 0)
        return &http.calls[i];
    return nullptr;
  }
};

void run_smoke() {
  srand(2024);
  World w;
  w.run(1000);

  // Un comando breve para tener hechos de ACK deterministas ademas de la telemetria.
  check(w.app_writes(1, kBleOpFindMe, 1), "escritura de COMMAND");
  w.run(300);

  BleLocation loc;
  check(w.location(&loc), "BLE LOCATION decode");
  BleStatus st;
  check(w.status(&st), "BLE STATUS decode");
  uint16_t id = 0;
  uint8_t result = 0xFF;
  check(w.app_gets_ack(&id, &result), "COMMAND_ACK recibido");

  printf("scenario=smoke\n");
  printf("dev_id=0x%04X\n", static_cast<unsigned>(kDev));
  printf("simulated_ms=%u\n", static_cast<unsigned>(w.now));
  printf("location.fix=%u\n", static_cast<unsigned>(loc.fix));
  printf("location.lat_e7=%d\n", loc.lat_e7);
  printf("location.lon_e7=%d\n", loc.lon_e7);
  printf("status.collar_online=%u\n", st.collar_online ? 1u : 0u);
  printf("status.battery_pct=%u\n", static_cast<unsigned>(st.battery_pct));
  printf("status.age_s=%u\n", static_cast<unsigned>(st.age_s));
  printf("unit.link.online=%u\n", w.unit->link().online() ? 1u : 0u);
  printf("unit.stats.rx_rejected=%u\n", static_cast<unsigned>(w.unit->stats().rx_rejected));
  printf("ble.ack.cmd_id=%u\n", static_cast<unsigned>(id));
  printf("ble.ack.result=%u\n", static_cast<unsigned>(result));
  printf("collar.find_me.active=%u\n", w.collar->find_me().active() ? 1u : 0u);
  printf("collar.commands_executed=%u\n", static_cast<unsigned>(w.collar->stats().commands_executed));

  check(loc.fix == kBleFix3d, "fix 3D");
  check(loc.lat_e7 == -346037220, "latitud");
  check(loc.lon_e7 == -583815920, "longitud");
  check(st.collar_online, "collar online");
  check(st.battery_pct == 77, "bateria");
  check(w.unit->link().online(), "enlace online");
  check(w.unit->stats().rx_rejected == 0, "ninguna trama rechazada");
  check(id == 1, "id del ACK");
  check(result == kBleResultOk, "resultado del ACK");
  check(w.collar->find_me().active(), "el collar suena");
  check(w.collar->stats().commands_executed == 1, "comando ejecutado una sola vez");
  capture_evidence(w, nullptr, nullptr);
}

void run_cloud_bridge_smoke() {
  srand(2024);
  World w;
  CloudHttp http;
  FakeOut out;
  CloudBridge bridge(&http, &w.app, &out, 0x1234);
  bridge.set_unix_time(g_unix_time);
  bridge.enable(true);
  w.bridge = &bridge;

  check(bridge.enabled(), "puente activo");
  check(w.app.connected(), "celular conectado por el puente");

  for (uint32_t t = 0; t < 100; t += 10) {
    http.clock_ms = w.now + 10;  // World::run(10) avanza el reloj antes de tickear
    w.run(10);
  }

  printf("scenario=cloud_bridge_smoke\n");
  printf("bridge.enabled=%u\n", bridge.enabled() ? 1u : 0u);
  printf("http.calls=%u\n", static_cast<unsigned>(http.calls.size()));
  printf("http.ingest=%u\n", static_cast<unsigned>(http.count("/v1/ingest")));
  printf("http.poll=%u\n", static_cast<unsigned>(http.count("/v1/bridge/commands")));
  printf("stats.reports_ok=%u\n", static_cast<unsigned>(bridge.stats().reports_ok));
  printf("stats.http_failures=%u\n", static_cast<unsigned>(bridge.stats().http_failures));

  check(http.count("/v1/ingest") == 1, "exactamente un /v1/ingest");
  check(!http.calls.empty() && http.calls[0].method == HttpMethod::Post, "ingest por POST");
  check(bridge.stats().reports_ok == 1, "reporte aceptado por la nube");
  check(bridge.stats().http_failures == 0, "sin fallos HTTP");
  check(out.has("nube: reporte seq="), "log del reporte");
  capture_evidence(w, &http, &bridge);
}

void run_telemetry_uplink() {
  srand(2024);
  World w;
  CloudHttp http;
  FakeOut out;
  CloudBridge bridge(&http, &w.app, &out, 0x1234);
  bridge.set_unix_time(g_unix_time);
  bridge.enable(true);
  w.bridge = &bridge;

  // La unidad refresca STATUS cada 10 s: hace falta correr varios periodos para
  // tener mas de un reporte y poder comprobar seq y cadencia.
  for (uint32_t t = 0; t < 25000; t += 10) {
    http.clock_ms = w.now + 10;  // World::run(10) avanza el reloj antes de tickear
    w.run(10);
  }

  const size_t n = http.count("/v1/ingest");
  printf("scenario=telemetry_uplink\n");
  printf("ingests=%u\n", static_cast<unsigned>(n));
  printf("reports_ok=%u\n", static_cast<unsigned>(bridge.stats().reports_ok));

  check(n >= 2, "al menos dos reportes");
  unsigned prev_seq = 0;
  uint32_t prev_at = 0;
  for (size_t i = 0; i < n; ++i) {
    const HttpCall* c = http.nth_ingest(i);
    if (c == nullptr) {
      check(false, "reporte inexistente");
      continue;
    }
    unsigned seq = 0;
    unsigned ts = 0;
    const bool has_seq = json_u32(c->body, "seq", &seq);
    const bool has_ts = json_u32(c->body, "ts", &ts);
    const bool fields = c->body.find("\"location\"") != std::string::npos &&
                        c->body.find("\"battery_pct\"") != std::string::npos &&
                        c->body.find("\"collar_online\"") != std::string::npos &&
                        c->body.find("\"fw_version\"") != std::string::npos &&
                        c->body.find("\"seq\"") != std::string::npos &&
                        c->body.find("\"ts\"") != std::string::npos;

    printf("ingest[%u] path=/v1/ingest at_ms=%u status=%d seq=%u ts=%u fields=%s\n",
           static_cast<unsigned>(i), static_cast<unsigned>(c->at_ms), c->status, seq, ts,
           fields ? "location,battery_pct,collar_online,fw_version,seq,ts" : "INCOMPLETO");

    check(c->status == 200, "respuesta 200 del ingest");
    check(fields, "campos requeridos en el body");
    check(has_seq && has_ts, "seq y ts numericos");
    check(i == 0 || seq > prev_seq, "seq estrictamente creciente");
    check(i == 0 || c->at_ms - prev_at >= 1000, "maximo un reporte por segundo");
    prev_seq = seq;
    prev_at = c->at_ms;
  }
  check(bridge.stats().reports_ok == n, "todos los reportes aceptados");
  capture_evidence(w, &http, &bridge);
}

void run_find_me_acked() {
  srand(2024);
  World w;
  CloudHttp http;
  FakeOut out;
  CloudBridge bridge(&http, &w.app, &out, 0x1234);
  bridge.set_unix_time(g_unix_time);
  bridge.enable(true);
  w.bridge = &bridge;

  http.commands.push_back("{\"id\":\"cmd-7\",\"dps\":{\"find_me\":10}}");

  uint32_t cmds_when_ack_posted = 0;
  size_t seen_ack_calls = 0;
  for (uint32_t t = 0; t < 300; t += 10) {
    http.clock_ms = w.now + 10;  // World::run(10) avanza el reloj antes de tickear
    w.run(10);
    const size_t acks = http.count("/v1/bridge/commands/");
    if (acks > seen_ack_calls) {
      cmds_when_ack_posted = w.collar->stats().commands_executed;
      seen_ack_calls = acks;
    }
  }

  const char* kAckPrefix = "/v1/bridge/commands/";
  const HttpCall* ack = nullptr;
  for (size_t i = 0; i < http.calls.size(); ++i) {
    if (http.calls[i].path.compare(0, strlen(kAckPrefix), kAckPrefix) == 0) {
      ack = &http.calls[i];
      break;
    }
  }

  printf("scenario=find_me_acked\n");
  printf("cmds_executed=%u\n", static_cast<unsigned>(w.collar->stats().commands_executed));
  printf("ble.ack_notifies=%u\n", static_cast<unsigned>(w.app.ack_notifies()));
  printf("collar.find_me.active=%u\n", w.collar->find_me().active() ? 1u : 0u);
  printf("stats.cmds_received=%u\n", static_cast<unsigned>(bridge.stats().cmds_received));
  printf("stats.cmds_acked=%u\n", static_cast<unsigned>(bridge.stats().cmds_acked));
  if (ack != nullptr) {
    printf("ack.path=%s\n", ack->path.c_str());
    printf("ack.body=%s\n", ack->body.c_str());
    printf("ack.status=%d\n", ack->status);
    printf("cmds_when_ack_posted=%u\n", static_cast<unsigned>(cmds_when_ack_posted));
  }

  check(bridge.stats().cmds_received == 1, "un comando recibido de la nube");
  check(w.collar->stats().commands_executed == 1, "FIND_ME llego por LoRa y se ejecuto");
  check(w.collar->find_me().active(), "el collar suena");
  check(w.app.ack_notifies() >= 1, "ACK BLE real de la unidad");
  check(seen_ack_calls == 1, "un solo POST de confirmacion");
  check(ack != nullptr, "POST de confirmacion presente");
  if (ack != nullptr) {
    check(ack->path == "/v1/bridge/commands/cmd-7/ack", "path exacto del ACK");
    check(ack->body == "{\"result\":\"ok\"}", "body exacto del ACK");
    check(ack->status == 200, "ACK aceptado por la nube");
    check(cmds_when_ack_posted >= 1, "no se confirma ok antes del ACK del collar");
  }
  check(bridge.stats().cmds_acked == 1, "comando confirmado en la nube");
  capture_evidence(w, &http, &bridge);
}

void run_find_me_no_ack() {
  CloudRig r;
  r.http.commands.push_back("{\"id\":\"cmd-noack\",\"dps\":{\"find_me\":10}}");
  r.w.unit_to_collar = false;
  r.step(6000);

  const HttpCall* ack = r.ack_call();
  printf("scenario=find_me_no_ack\n");
  printf("cmds_executed=%u\n", static_cast<unsigned>(r.w.collar->stats().commands_executed));
  printf("ble.ack_notifies=%u\n", static_cast<unsigned>(r.w.app.ack_notifies()));
  printf("stats.cmds_acked=%u\n", static_cast<unsigned>(r.bridge.stats().cmds_acked));
  if (ack != nullptr) {
    printf("ack.path=%s\n", ack->path.c_str());
    printf("ack.body=%s\n", ack->body.c_str());
  }

  check(r.w.collar->stats().commands_executed == 0, "el collar nunca recibio el comando");
  check(r.w.app.ack_notifies() >= 1, "la unidad notifico sin respuesta");
  check(r.bridge.stats().cmds_acked == 1, "timeout confirmado en la nube");
  check(ack != nullptr, "POST de confirmacion presente");
  if (ack != nullptr) {
    check(ack->path == "/v1/bridge/commands/cmd-noack/ack", "path exacto del ACK");
    check(ack->body == "{\"result\":\"error\",\"detail\":\"sin respuesta del collar\"}",
          "detail de sin respuesta");
  }
  capture_evidence(r.w, &r.http, &r.bridge);
}

void run_find_me_retry() {
  CloudRig r;
  r.http.commands.push_back("{\"id\":\"cmd-retry\",\"dps\":{\"find_me\":10}}");
  r.w.unit_to_collar = false;
  r.step(2500);
  r.w.unit_to_collar = true;
  r.step(1500);

  const HttpCall* ack = r.ack_call();
  printf("scenario=find_me_retry\n");
  printf("cmds_executed=%u\n", static_cast<unsigned>(r.w.collar->stats().commands_executed));
  printf("commands_repeated=%u\n", static_cast<unsigned>(r.w.collar->stats().commands_repeated));
  printf("radio_tx_ok=%u\n", static_cast<unsigned>(r.w.unit->stats().radio_tx_ok));
  printf("stats.cmds_acked=%u\n", static_cast<unsigned>(r.bridge.stats().cmds_acked));
  if (ack != nullptr) {
    printf("ack.path=%s\n", ack->path.c_str());
    printf("ack.body=%s\n", ack->body.c_str());
  }

  check(r.w.unit->stats().radio_tx_ok >= 2, "hubo reintentos por LoRa");
  check(r.w.collar->stats().commands_executed == 1, "ejecutado una sola vez");
  check(r.w.collar->stats().commands_repeated == 0, "sin reejecuciones");
  check(ack != nullptr && ack->body == "{\"result\":\"ok\"}", "ACK ok tras el reintento");
  check(r.bridge.stats().cmds_acked == 1, "comando confirmado en la nube");
  capture_evidence(r.w, &r.http, &r.bridge);
}

void run_find_me_stop() {
  CloudRig r;
  r.http.commands.push_back("{\"id\":\"cmd-start\",\"dps\":{\"find_me\":60}}");
  r.http.commands.push_back("{\"id\":\"cmd-stop\",\"dps\":{\"find_me\":0}}");
  r.step(4000);

  const HttpCall* first = r.ack_call(0);
  const HttpCall* second = r.ack_call(1);
  printf("scenario=find_me_stop\n");
  printf("cmds_executed=%u\n", static_cast<unsigned>(r.w.collar->stats().commands_executed));
  printf("collar.find_me.active=%u\n", r.w.collar->find_me().active() ? 1u : 0u);
  printf("acks=%u\n", static_cast<unsigned>(r.http.count("/v1/bridge/commands/")));
  if (first != nullptr) printf("ack[0].path=%s body=%s\n", first->path.c_str(), first->body.c_str());
  if (second != nullptr) printf("ack[1].path=%s body=%s\n", second->path.c_str(), second->body.c_str());

  check(r.w.collar->stats().commands_executed == 2, "inicio y detencion ejecutados");
  check(!r.w.collar->find_me().active(), "el collar dejo de sonar");
  check(r.http.count("/v1/bridge/commands/") == 2, "dos confirmaciones");
  check(first != nullptr && first->path == "/v1/bridge/commands/cmd-start/ack" &&
            first->body == "{\"result\":\"ok\"}",
        "ACK del inicio");
  check(second != nullptr && second->path == "/v1/bridge/commands/cmd-stop/ack" &&
            second->body == "{\"result\":\"ok\"}",
        "ACK de la detencion");
  check(r.bridge.stats().cmds_acked == 2, "ambos comandos confirmados");
  capture_evidence(r.w, &r.http, &r.bridge);
}

void run_unsupported_cloud_command() {
  CloudRig r;
  r.http.commands.push_back("{\"id\":\"cmd-bad\",\"dps\":{\"volumen\":3}}");
  r.step(1000);

  const HttpCall* ack = r.ack_call();
  printf("scenario=unsupported_cloud_command\n");
  printf("stats.cmds_received=%u\n", static_cast<unsigned>(r.bridge.stats().cmds_received));
  printf("radio_tx_ok=%u\n", static_cast<unsigned>(r.w.unit->stats().radio_tx_ok));
  printf("cmds_executed=%u\n", static_cast<unsigned>(r.w.collar->stats().commands_executed));
  if (ack != nullptr) {
    printf("ack.path=%s\n", ack->path.c_str());
    printf("ack.body=%s\n", ack->body.c_str());
  }

  check(r.bridge.stats().cmds_received == 1, "comando recibido de la nube");
  check(r.w.unit->stats().radio_tx_ok == 0, "sin envio LoRa");
  check(r.w.collar->stats().commands_executed == 0, "nada ejecutado en el collar");
  check(r.w.app.acks_pending() == 0, "sin ACK BLE de comando");
  check(ack != nullptr && ack->path == "/v1/bridge/commands/cmd-bad/ack", "path exacto del ACK");
  check(ack != nullptr && ack->body == "{\"result\":\"error\",\"detail\":\"comando no soportado\"}",
        "detail de comando no soportado");
  check(r.bridge.stats().cmds_acked == 1, "error confirmado en la nube");
  capture_evidence(r.w, &r.http, &r.bridge);
}

}  // namespace

int main(int argc, char** argv) {
  g_contract_violations = 0;
  g_inject_bad_request = false;
  g_unix_time = 1762776000;
  g_evidence = Evidence();

  const char* scenario = nullptr;
  std::string evidence_dir;
  for (int i = 1; i < argc; ++i) {
    if (strcmp(argv[i], "--scenario") == 0 && i + 1 < argc) {
      scenario = argv[++i];
    } else if (strcmp(argv[i], "--inject-bad-request") == 0) {
      g_inject_bad_request = true;  // control negativo: verificar que el contrato rompe el run
    } else if (strcmp(argv[i], "--evidence") == 0 && i + 1 < argc) {
      evidence_dir = argv[++i];
    } else if (strcmp(argv[i], "--unix-time") == 0 && i + 1 < argc) {
      g_unix_time = static_cast<uint32_t>(strtoul(argv[++i], nullptr, 10));
    } else {
      fprintf(stderr,
              "uso: %s --scenario <nombre> [--inject-bad-request] [--evidence <dir>] "
              "[--unix-time <s>]\n",
              argv[0]);
      return 2;
    }
  }
  struct Scenario {
    const char* name;
    void (*run)();
    const char* label;
  };
  static const Scenario scenarios[] = {
      {"smoke", run_smoke, "SMOKE"},
      {"cloud_bridge_smoke", run_cloud_bridge_smoke, "CLOUD BRIDGE SMOKE"},
      {"telemetry_uplink", run_telemetry_uplink, "TELEMETRY UPLINK"},
      {"find_me_acked", run_find_me_acked, "FIND ME ACKED"},
      {"find_me_no_ack", run_find_me_no_ack, "FIND ME NO ACK"},
      {"find_me_retry", run_find_me_retry, "FIND ME RETRY"},
      {"find_me_stop", run_find_me_stop, "FIND ME STOP"},
      {"unsupported_cloud_command", run_unsupported_cloud_command, "UNSUPPORTED CLOUD COMMAND"},
  };
  const Scenario* chosen = nullptr;
  for (size_t i = 0; i < sizeof(scenarios) / sizeof(scenarios[0]); ++i) {
    if (scenario != nullptr && strcmp(scenario, scenarios[i].name) == 0) chosen = &scenarios[i];
  }
  if (chosen == nullptr) {
    fprintf(stderr,
            "escenario desconocido: %s (disponibles: smoke, cloud_bridge_smoke, "
            "telemetry_uplink, find_me_acked, find_me_no_ack, find_me_retry, "
            "find_me_stop, unsupported_cloud_command)\n",
            scenario != nullptr ? scenario : "(ninguno)");
    return 2;
  }

  g_evidence.scenario = scenario;
  chosen->run();
  if (g_contract_violations != 0) {
    printf("%d VIOLACIONES DE CONTRATO\n", g_contract_violations);
    failures += g_contract_violations;
  }

  g_evidence.ok = failures == 0;
  if (!evidence_dir.empty() && !write_evidence(evidence_dir, scenario)) {
    printf("FAIL evidencia\n");
    ++failures;
  }

  if (failures != 0) {
    printf("%d CHECKS FALLIDOS\n", failures);
    return 1;
  }
  printf("%s OK\n", chosen->label);
  return 0;
}
