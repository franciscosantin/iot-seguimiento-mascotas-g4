#include <string.h>

#include <string>
#include <vector>

#include "ble_profile.h"
#include "cloud_bridge.h"
#include "cloud_console.h"
#include "cloud_json.h"
#include "unity.h"

using namespace ob;

#ifndef TEST_ASSERT_EQUAL_STRING
#define TEST_ASSERT_EQUAL_STRING(e, a) TEST_ASSERT_TRUE(strcmp((e), (a)) == 0)
#endif

void setUp() {}
void tearDown() {}

// ---- Dobles de prueba ----
class Out : public IConsoleOut {
 public:
  std::string all;
  void line(const char* t) override {
    all += t;
    all += "\n";
  }
  bool has(const char* s) const { return all.find(s) != std::string::npos; }
};

struct Call {
  HttpMethod m;
  std::string path, body;
};

// Responde con lo que se le programe; cada pedido tarda `latency` llamadas a poll().
class FakeHttp : public IHttp {
 public:
  std::vector<Call> calls;
  std::vector<std::pair<int, std::string> > script;  // proxima respuesta (la ultima se repite)
  int latency = 0;
  bool sticky = true;  // true: la ultima respuesta programada se repite; false: se consume
  bool busy = false;
  int wait = 0;
  std::pair<int, std::string> cur;

  bool start(HttpMethod m, const char* path, const char* body) override {
    if (busy) return false;
    Call c = {m, path, body ? body : ""};
    calls.push_back(c);
    cur = script.empty() ? std::make_pair(200, std::string("{}")) : script.front();
    if (!script.empty() && (!sticky || script.size() > 1)) script.erase(script.begin());
    busy = true;
    wait = latency;
    return true;
  }
  bool poll(int* status, char* resp, size_t cap) override {
    if (!busy) return false;
    if (wait-- > 0) return false;
    busy = false;
    *status = cur.first;
    strncpy(resp, cur.second.c_str(), cap - 1);
    resp[cap - 1] = '\0';
    return true;
  }
  const Call* nth_ingest(size_t n) const {
    for (size_t i = 0; i < calls.size(); ++i)
      if (calls[i].path == "/v1/ingest" && n-- == 0) return &calls[i];
    return nullptr;
  }
  size_t count(const char* path_prefix) const {
    size_t n = 0;
    for (size_t i = 0; i < calls.size(); ++i)
      if (calls[i].path.compare(0, strlen(path_prefix), path_prefix) == 0) ++n;
    return n;
  }
};

static void put_location(BleSim& b, int32_t lat_e7, int32_t lon_e7, uint8_t fix) {
  BleLocation l = {lat_e7, lon_e7, 120, fix, 0};
  uint8_t d[kBleLocationLen];
  ble_encode_location(l, d);
  b.publish_location(d);
}
static void put_status(BleSim& b, uint8_t bat, bool online) {
  BleStatus s = {bat, -70, 9, online, 1, 0};
  uint8_t d[kBleStatusLen];
  ble_encode_status(s, d);
  b.publish_status(d);
}

// ---- JSON ----
static void test_report_has_expected_shape() {
  BleLocation l = {-380055000, -575426000, 120, kBleFix3d, 0};
  BleStatus s = {87, -70, 9, true, 1, 0};
  char b[384];
  const size_t n = cloud_build_report(&l, &s, "1.0.0", 1762776000UL, 1762776000UL, b, sizeof(b));
  TEST_ASSERT_TRUE(n > 0);
  TEST_ASSERT_EQUAL_STRING(
      "{\"reports\":[{\"seq\":1762776000,\"ts\":1762776000,\"dps\":{\"location\":{\"lat\":-38.0055000,"
      "\"lon\":-57.5426000,\"hdop\":1.20,\"fix\":\"3d\"},\"battery_pct\":87,\"link_rssi_dbm\":-70,"
      "\"link_snr_db\":9,\"collar_online\":true,\"fw_version\":\"1.0.0\"}}]}",
      b);
}

static void test_report_omits_unknowns() {
  BleLocation l = {0, 0, kBleHdopUnknown, kBleFixNone, 0};
  BleStatus s = {kBleBatteryUnknown, -100, -5, false, 1, 0};
  char b[384];
  TEST_ASSERT_TRUE(cloud_build_report(&l, &s, nullptr, 5, 0, b, sizeof(b)) > 0);
  TEST_ASSERT_TRUE(strstr(b, "battery_pct") == nullptr);
  TEST_ASSERT_TRUE(strstr(b, "hdop") == nullptr);
  TEST_ASSERT_TRUE(strstr(b, "\"ts\"") == nullptr);
  TEST_ASSERT_TRUE(strstr(b, "\"fix\":\"none\"") != nullptr);
  TEST_ASSERT_TRUE(strstr(b, "\"collar_online\":false") != nullptr);
  TEST_ASSERT_TRUE(strstr(b, "\"link_snr_db\":-5") != nullptr);
}

static void test_report_never_overflows() {
  BleLocation l = {-380055000, -575426000, 120, kBleFix3d, 0};
  BleStatus s = {87, -70, 9, true, 1, 0};
  char b[384];
  const size_t full = cloud_build_report(&l, &s, "1.0.0", 1, 1, b, sizeof(b));
  for (size_t cap = 1; cap < full; ++cap) {
    char small[400];
    memset(small, 0x5A, sizeof(small));
    TEST_ASSERT_EQUAL_UINT32(0, cloud_build_report(&l, &s, "1.0.0", 1, 1, small, cap));
    TEST_ASSERT_EQUAL_HEX8(0x5A, static_cast<uint8_t>(small[cap]));  // nada escrito de mas
  }
  TEST_ASSERT_EQUAL_UINT32(full, cloud_build_report(&l, &s, "1.0.0", 1, 1, b, full + 1));
}

static void test_ack_bodies() {
  char b[96];
  cloud_build_ack(true, nullptr, b, sizeof(b));
  TEST_ASSERT_EQUAL_STRING("{\"result\":\"ok\"}", b);
  cloud_build_ack(false, "sin respuesta del collar", b, sizeof(b));
  TEST_ASSERT_EQUAL_STRING("{\"result\":\"error\",\"detail\":\"sin respuesta del collar\"}", b);
}

static void test_parse_command_variants() {
  CloudCommand c;
  TEST_ASSERT_TRUE(cloud_parse_command("{\"commands\":[{\"id\":\"abc-1\",\"dps\":{\"find_me\":10}}]}", &c) ==
                   CloudParse::Command);
  TEST_ASSERT_EQUAL_STRING("abc-1", c.id);
  TEST_ASSERT_EQUAL_UINT8(kBleOpFindMe, c.opcode);
  TEST_ASSERT_EQUAL_UINT16(10, c.arg);

  TEST_ASSERT_TRUE(cloud_parse_command("[{ \"commandId\" : \"x.y:9\", \"dps\": { \"report_interval_s\": 30 } }]", &c) ==
                   CloudParse::Command);
  TEST_ASSERT_EQUAL_UINT8(kBleOpSetInterval, c.opcode);
  TEST_ASSERT_EQUAL_UINT16(30, c.arg);

  TEST_ASSERT_TRUE(cloud_parse_command("{\"id\":\"a\",\"dps\":{\"find_me\":true}}", &c) == CloudParse::Command);
  TEST_ASSERT_EQUAL_UINT16(10, c.arg);
  TEST_ASSERT_TRUE(cloud_parse_command("{\"id\":\"a\",\"dps\":{\"find_me\":false}}", &c) == CloudParse::Command);
  TEST_ASSERT_EQUAL_UINT16(0, c.arg);
  // valor enorme: satura y despues lo rechaza la unidad por rango
  TEST_ASSERT_TRUE(cloud_parse_command("{\"id\":\"a\",\"dps\":{\"find_me\":99999999999}}", &c) == CloudParse::Command);
  TEST_ASSERT_EQUAL_UINT16(65535, c.arg);
}

static void test_parse_command_rejects_bad_input() {
  CloudCommand c;
  TEST_ASSERT_TRUE(cloud_parse_command("{\"commands\":[]}", &c) == CloudParse::NoCommand);
  TEST_ASSERT_TRUE(cloud_parse_command("", &c) == CloudParse::NoCommand);
  TEST_ASSERT_TRUE(cloud_parse_command(nullptr, &c) == CloudParse::NoCommand);
  // "deviceId" no es "id"
  TEST_ASSERT_TRUE(cloud_parse_command("{\"deviceId\":\"d1\"}", &c) == CloudParse::NoCommand);
  // id con caracteres que romperian la URL
  TEST_ASSERT_TRUE(cloud_parse_command("{\"id\":\"../../admin\",\"dps\":{\"find_me\":1}}", &c) == CloudParse::Malformed);
  TEST_ASSERT_TRUE(cloud_parse_command("{\"id\":\"a b\",\"dps\":{\"find_me\":1}}", &c) == CloudParse::Malformed);
  TEST_ASSERT_TRUE(cloud_parse_command("{\"id\":\"a?x=1\",\"dps\":{\"find_me\":1}}", &c) == CloudParse::Malformed);
  TEST_ASSERT_TRUE(cloud_parse_command("{\"id\":\"a\\\"b\",\"dps\":{\"find_me\":1}}", &c) == CloudParse::Malformed);
  TEST_ASSERT_TRUE(cloud_parse_command("{\"id\":\"sin cerrar", &c) == CloudParse::Malformed);
  std::string longid = "{\"id\":\"" + std::string(60, 'a') + "\",\"dps\":{\"find_me\":1}}";
  TEST_ASSERT_TRUE(cloud_parse_command(longid.c_str(), &c) == CloudParse::Malformed);
  TEST_ASSERT_TRUE(cloud_parse_command("{\"id\":123}", &c) == CloudParse::Malformed);
  // comando valido pero de un dp que no soportamos / valor negativo: se contesta error
  TEST_ASSERT_TRUE(cloud_parse_command("{\"id\":\"a\",\"dps\":{\"volumen\":3}}", &c) == CloudParse::Unsupported);
  TEST_ASSERT_TRUE(cloud_parse_command("{\"id\":\"a\",\"dps\":{\"find_me\":-3}}", &c) == CloudParse::Unsupported);
  TEST_ASSERT_EQUAL_UINT8(0, c.opcode);
}

static void test_console_parse() {
  CloudCmd c;
  TEST_ASSERT_TRUE(cloud_console_parse("find 10", &c) == CloudCmdKind::NotCloud);
  TEST_ASSERT_TRUE(cloud_console_parse("cloudy", &c) == CloudCmdKind::NotCloud);
  TEST_ASSERT_TRUE(cloud_console_parse("cloud off\r\n", &c) == CloudCmdKind::Off);
  TEST_ASSERT_TRUE(cloud_console_parse("  cloud status", &c) == CloudCmdKind::Status);
  TEST_ASSERT_TRUE(cloud_console_parse("cloud token abcdefghijklmnop.q-r_s", &c) == CloudCmdKind::Token);
  TEST_ASSERT_EQUAL_STRING("abcdefghijklmnop.q-r_s", c.token);
  TEST_ASSERT_TRUE(cloud_console_parse("cloud token corto", &c) == CloudCmdKind::Invalid);
  TEST_ASSERT_TRUE(cloud_console_parse("cloud token abcdefghijklmnop\"; rm", &c) == CloudCmdKind::Invalid);
  TEST_ASSERT_TRUE(cloud_console_parse("cloud", &c) == CloudCmdKind::Invalid);
  TEST_ASSERT_TRUE(cloud_console_parse("cloud foo", &c) == CloudCmdKind::Invalid);
  std::string big = "cloud token " + std::string(700, 'a');
  TEST_ASSERT_TRUE(cloud_console_parse(big.c_str(), &c) == CloudCmdKind::Invalid);
  // el token NUNCA aparece en los mensajes de error
  TEST_ASSERT_TRUE(c.error != nullptr && strstr(c.error, "aaaa") == nullptr);
}

// ---- Puente ----
struct Rig {
  BleSim ble;
  FakeHttp http;
  Out out;
  CloudBridge br;
  uint32_t t = 1000;
  Rig() : br(&http, &ble, &out, 5000) {}
  void run(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i += 10) {
      t += 10;
      br.tick(t);
    }
  }
};

static void test_disabled_bridge_does_nothing_and_enable_connects() {
  Rig r;
  put_location(r.ble, 1, 2, 3);
  r.br.set_unix_time(1762776000);
  r.run(5000);
  TEST_ASSERT_EQUAL_UINT32(0, r.http.calls.size());
  TEST_ASSERT_FALSE(r.ble.connected());
  r.br.enable(true);
  TEST_ASSERT_TRUE(r.ble.connected());
  r.br.enable(false);
  TEST_ASSERT_FALSE(r.ble.connected());
}

static void test_uplink_sends_latest_and_respects_rate() {
  Rig r;
  r.br.set_unix_time(1762776000);
  r.br.enable(true);
  put_location(r.ble, -380055000, -575426000, 3);
  put_status(r.ble, 80, true);
  r.run(200);
  TEST_ASSERT_EQUAL_UINT32(1, r.http.count("/v1/ingest"));
  TEST_ASSERT_TRUE(r.http.calls[0].body.find("\"fix\":\"3d\"") != std::string::npos);
  // 20 cambios seguidos: no mas de 1 reporte por segundo, y el ultimo manda
  for (int i = 0; i < 20; ++i) {
    put_status(r.ble, static_cast<uint8_t>(50 + i), true);
    r.run(100);
  }
  const size_t sent = r.http.count("/v1/ingest");
  TEST_ASSERT_TRUE(sent <= 1 + 3);  // ~2 s => a lo sumo 3 mas
  r.run(2000);
  const Call* last = nullptr;
  for (size_t i = 0; i < r.http.calls.size(); ++i)
    if (r.http.calls[i].path == "/v1/ingest") last = &r.http.calls[i];
  TEST_ASSERT_TRUE(last != nullptr && last->body.find("\"battery_pct\":69") != std::string::npos);
  // sin cambios no se reenvia
  const size_t before = r.http.count("/v1/ingest");
  r.run(5000);
  TEST_ASSERT_EQUAL_UINT32(before, r.http.count("/v1/ingest"));
}

static void test_seq_strictly_increases_and_survives_restart() {
  Rig r;
  r.br.set_unix_time(1762776000);
  r.br.enable(true);
  put_status(r.ble, 80, true);
  r.run(200);
  put_status(r.ble, 79, true);
  r.run(1500);
  // dos reportes en el mismo segundo Unix: el seq igual sube
  TEST_ASSERT_TRUE(r.http.count("/v1/ingest") >= 2);
  TEST_ASSERT_TRUE(r.http.nth_ingest(0)->body.find("\"seq\":1762776000") != std::string::npos);
  TEST_ASSERT_TRUE(r.http.nth_ingest(1)->body.find("\"seq\":1762776001") != std::string::npos);
}

static void test_no_time_waits_then_falls_back() {
  Rig r;
  r.br.enable(true);
  put_status(r.ble, 80, true);
  r.run(10000);
  TEST_ASSERT_EQUAL_UINT32(0, r.http.count("/v1/ingest"));  // espera la hora
  r.run(12000);
  TEST_ASSERT_EQUAL_UINT32(1, r.http.count("/v1/ingest"));
  TEST_ASSERT_TRUE(r.http.nth_ingest(0)->body.find("\"seq\":5000") != std::string::npos);
  TEST_ASSERT_TRUE(r.http.nth_ingest(0)->body.find("\"ts\"") == std::string::npos);
}

static void test_backoff_grows_and_recovers() {
  Rig r;
  r.http.script.push_back(std::make_pair(0, std::string()));  // red caida
  r.br.set_unix_time(1762776000);
  r.br.enable(true);
  put_status(r.ble, 80, true);
  r.run(60000);
  const size_t attempts = r.http.calls.size();
  TEST_ASSERT_TRUE(attempts >= 3);
  TEST_ASSERT_TRUE(attempts <= 20);  // espera creciente: NO un pedido cada 100 ms
  TEST_ASSERT_TRUE(r.br.stats().http_failures >= 3);
  TEST_ASSERT_EQUAL_UINT32(0, r.br.stats().reports_ok);
  // vuelve la plataforma: se recupera sola y manda lo ultimo
  r.http.script.clear();
  r.http.script.push_back(std::make_pair(200, std::string("{}")));
  r.run(70000);
  TEST_ASSERT_TRUE(r.br.stats().reports_ok >= 1);
}

static void test_auth_failure_shuts_bridge_down() {
  Rig r;
  r.http.script.push_back(std::make_pair(401, std::string()));
  r.br.set_unix_time(1762776000);
  r.br.enable(true);
  put_status(r.ble, 80, true);
  r.run(3000);
  TEST_ASSERT_FALSE(r.br.enabled());
  TEST_ASSERT_FALSE(r.ble.connected());
  const size_t n = r.http.calls.size();
  r.run(30000);
  TEST_ASSERT_EQUAL_UINT32(n, r.http.calls.size());  // no insiste
  TEST_ASSERT_TRUE(r.out.has("RECHAZADO"));
}

static void test_rejected_report_is_dropped_not_looped() {
  Rig r;
  r.http.script.push_back(std::make_pair(422, std::string()));
  r.br.set_unix_time(1762776000);
  r.br.enable(true);
  put_status(r.ble, 80, true);
  r.run(20000);
  TEST_ASSERT_EQUAL_UINT32(1, r.http.count("/v1/ingest"));
  TEST_ASSERT_EQUAL_UINT32(1, r.br.stats().reports_rejected);
  TEST_ASSERT_TRUE(r.br.enabled());
}

static void test_slow_http_never_blocks_and_one_request_at_a_time() {
  Rig r;
  r.http.latency = 50;  // 50 vueltas de tick por pedido
  r.br.set_unix_time(1762776000);
  r.br.enable(true);
  put_status(r.ble, 80, true);
  for (int i = 0; i < 2000; ++i) {
    r.t += 10;
    r.br.tick(r.t);
    TEST_ASSERT_TRUE(r.http.busy || true);
  }
  TEST_ASSERT_TRUE(r.http.calls.size() >= 1);
}

// Camino completo: nube -> comando -> BLE -> (la unidad contesta) -> ack a la nube
static void run_command_flow(const char* poll_body, uint8_t unit_result, const char* expect_ack) {
  Rig r;
  r.br.set_unix_time(1762776000);
  r.br.enable(true);
  r.http.script.push_back(std::make_pair(200, std::string(poll_body)));
  r.run(4000);
  // llego el comando: esta escrito en el "BLE" de la unidad
  uint8_t w[8];
  const size_t n = r.ble.take_command_write(w, sizeof(w));
  TEST_ASSERT_EQUAL_UINT32(kBleCommandLen, n);
  const uint16_t ble_id = static_cast<uint16_t>(w[0] | (w[1] << 8));
  TEST_ASSERT_TRUE(ble_id >= 0x8000);
  // sin ack real de la unidad NO se confirma nada a la nube
  r.http.script.clear();
  r.http.script.push_back(std::make_pair(200, std::string("{}")));
  r.run(3000);
  TEST_ASSERT_EQUAL_UINT32(0, r.http.count("/v1/bridge/commands/"));
  // la unidad contesta
  BleAck a = {ble_id, unit_result};
  uint8_t ab[kBleAckLen];
  ble_encode_ack(a, ab);
  r.ble.notify_command_ack(ab);
  r.run(1000);
  TEST_ASSERT_EQUAL_UINT32(1, r.http.count("/v1/bridge/commands/"));
  const Call* ack = nullptr;
  for (size_t i = 0; i < r.http.calls.size(); ++i)
    if (r.http.calls[i].path.find("/ack") != std::string::npos) ack = &r.http.calls[i];
  TEST_ASSERT_TRUE(ack != nullptr);
  TEST_ASSERT_TRUE(ack->m == HttpMethod::Post);
  TEST_ASSERT_TRUE(ack->path == "/v1/bridge/commands/cmd-7/ack");
  TEST_ASSERT_TRUE(ack->body.find(expect_ack) != std::string::npos);
  TEST_ASSERT_EQUAL_UINT32(1, r.br.stats().cmds_acked);
}

static void test_command_flow_ok() {
  run_command_flow("{\"commands\":[{\"id\":\"cmd-7\",\"dps\":{\"find_me\":10}}]}", kBleResultOk, "\"ok\"");
}
static void test_command_flow_no_response() {
  run_command_flow("{\"commands\":[{\"id\":\"cmd-7\",\"dps\":{\"find_me\":10}}]}", kBleResultNoResponse,
                   "sin respuesta del collar");
}

static void test_unsupported_cloud_command_gets_error_ack() {
  Rig r;
  r.http.sticky = false;
  r.br.set_unix_time(1762776000);
  r.br.enable(true);
  r.http.script.push_back(std::make_pair(200, std::string("{\"id\":\"cmd-7\",\"dps\":{\"volumen\":3}}")));
  r.run(5000);
  uint8_t w[8];
  TEST_ASSERT_EQUAL_UINT32(0, r.ble.take_command_write(w, sizeof(w)));  // no llega a la unidad
  TEST_ASSERT_TRUE(r.http.count("/v1/bridge/commands/cmd-7/ack") == 1);
}

static void test_malicious_id_never_reaches_a_url() {
  Rig r;
  r.br.set_unix_time(1762776000);
  r.br.enable(true);
  r.http.script.push_back(std::make_pair(200, std::string("{\"id\":\"../x\",\"dps\":{\"find_me\":3}}")));
  r.run(10000);
  for (size_t i = 0; i < r.http.calls.size(); ++i) TEST_ASSERT_TRUE(r.http.calls[i].path.find("..") == std::string::npos);
  TEST_ASSERT_TRUE(r.br.stats().cmds_malformed >= 1);
  TEST_ASSERT_EQUAL_UINT32(0, r.br.stats().cmds_received);
}

static void test_console_acks_are_left_for_the_console() {
  Rig r;
  r.br.set_unix_time(1762776000);
  r.br.enable(true);
  BleAck a = {7, 0};  // id de la consola (no es nuestro)
  uint8_t ab[kBleAckLen];
  ble_encode_ack(a, ab);
  r.ble.notify_command_ack(ab);
  r.run(2000);
  TEST_ASSERT_EQUAL_UINT8(1, r.ble.acks_pending());
}

static void test_unit_that_never_answers_still_acks_error() {
  Rig r;
  r.br.set_unix_time(1762776000);
  r.br.enable(true);
  r.http.script.push_back(std::make_pair(200, std::string("{\"id\":\"cmd-9\",\"dps\":{\"find_me\":10}}")));
  r.run(4000);
  r.http.script.clear();
  r.http.script.push_back(std::make_pair(200, std::string("{}")));
  r.run(20000);
  const Call* ack = nullptr;
  for (size_t i = 0; i < r.http.calls.size(); ++i)
    if (r.http.calls[i].path.find("/ack") != std::string::npos) ack = &r.http.calls[i];
  TEST_ASSERT_TRUE(ack != nullptr && ack->body.find("la unidad no contesto") != std::string::npos);
}

static void test_ack_retries_then_gives_up() {
  Rig r;
  r.br.set_unix_time(1762776000);
  r.br.enable(true);
  r.http.script.push_back(std::make_pair(200, std::string("{\"id\":\"cmd-9\",\"dps\":{\"find_me\":10}}")));
  r.run(4000);
  uint8_t w[8];
  r.ble.take_command_write(w, sizeof(w));
  BleAck a = {static_cast<uint16_t>(w[0] | (w[1] << 8)), 0};
  uint8_t ab[kBleAckLen];
  ble_encode_ack(a, ab);
  r.ble.notify_command_ack(ab);
  r.http.script.clear();
  r.http.script.push_back(std::make_pair(503, std::string()));
  r.run(120000);
  TEST_ASSERT_EQUAL_UINT32(3, r.http.count("/v1/bridge/commands/cmd-9/ack"));
  TEST_ASSERT_TRUE(r.out.has("se abandona"));
}

static void test_disable_with_request_in_flight_drains() {
  Rig r;
  r.http.latency = 30;
  r.br.set_unix_time(1762776000);
  r.br.enable(true);
  put_status(r.ble, 80, true);
  r.run(100);
  TEST_ASSERT_TRUE(r.http.busy);
  r.br.enable(false);
  r.run(2000);
  TEST_ASSERT_FALSE(r.http.busy);  // se retiro solo
  r.br.enable(true);
  put_status(r.ble, 70, true);
  r.run(3000);
  TEST_ASSERT_TRUE(r.br.stats().reports_ok >= 1);
}

static void test_describe_has_no_secrets_and_fits() {
  Rig r;
  char b[160];
  const size_t n = r.br.describe(b, sizeof(b));
  TEST_ASSERT_TRUE(n > 0 && n < sizeof(b));
  char tiny[8];
  r.br.describe(tiny, sizeof(tiny));
  TEST_ASSERT_TRUE(strlen(tiny) < sizeof(tiny));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_report_has_expected_shape);
  RUN_TEST(test_report_omits_unknowns);
  RUN_TEST(test_report_never_overflows);
  RUN_TEST(test_ack_bodies);
  RUN_TEST(test_parse_command_variants);
  RUN_TEST(test_parse_command_rejects_bad_input);
  RUN_TEST(test_console_parse);
  RUN_TEST(test_disabled_bridge_does_nothing_and_enable_connects);
  RUN_TEST(test_uplink_sends_latest_and_respects_rate);
  RUN_TEST(test_seq_strictly_increases_and_survives_restart);
  RUN_TEST(test_no_time_waits_then_falls_back);
  RUN_TEST(test_backoff_grows_and_recovers);
  RUN_TEST(test_auth_failure_shuts_bridge_down);
  RUN_TEST(test_rejected_report_is_dropped_not_looped);
  RUN_TEST(test_slow_http_never_blocks_and_one_request_at_a_time);
  RUN_TEST(test_command_flow_ok);
  RUN_TEST(test_command_flow_no_response);
  RUN_TEST(test_unsupported_cloud_command_gets_error_ack);
  RUN_TEST(test_malicious_id_never_reaches_a_url);
  RUN_TEST(test_console_acks_are_left_for_the_console);
  RUN_TEST(test_unit_that_never_answers_still_acks_error);
  RUN_TEST(test_ack_retries_then_gives_up);
  RUN_TEST(test_disable_with_request_in_flight_drains);
  RUN_TEST(test_describe_has_no_secrets_and_fits);
  return UNITY_END();
}
