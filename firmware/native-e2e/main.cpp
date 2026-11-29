// Runner nativo del harness punta a punta. Sin Unity, sin Arduino, sin red.
// Cada escenario imprime hechos deterministas y termina con OK o con un conteo de fallos.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fake_http.h"
#include "world.h"

using namespace ob;
using namespace ob::native_e2e;

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    printf("FAIL %s\n", what);
    ++failures;
  }
}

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
}

void run_cloud_bridge_smoke() {
  srand(2024);
  World w;
  FakeHttp http;
  FakeOut out;
  CloudBridge bridge(&http, &w.app, &out, 0x1234);
  bridge.set_unix_time(1762776000);
  bridge.enable(true);
  w.bridge = &bridge;

  check(bridge.enabled(), "puente activo");
  check(w.app.connected(), "celular conectado por el puente");

  w.run(100);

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
}

}  // namespace

int main(int argc, char** argv) {
  const char* scenario = nullptr;
  for (int i = 1; i < argc; ++i) {
    if (strcmp(argv[i], "--scenario") == 0 && i + 1 < argc) {
      scenario = argv[++i];
    } else {
      fprintf(stderr, "uso: %s --scenario <nombre>\n", argv[0]);
      return 2;
    }
  }
  if (scenario == nullptr ||
      (strcmp(scenario, "smoke") != 0 && strcmp(scenario, "cloud_bridge_smoke") != 0)) {
    fprintf(stderr, "escenario desconocido: %s (disponibles: smoke, cloud_bridge_smoke)\n",
            scenario != nullptr ? scenario : "(ninguno)");
    return 2;
  }

  if (strcmp(scenario, "smoke") == 0) {
    run_smoke();
  } else {
    run_cloud_bridge_smoke();
  }
  if (failures != 0) {
    printf("%d CHECKS FALLIDOS\n", failures);
    return 1;
  }
  printf("%s OK\n", strcmp(scenario, "smoke") == 0 ? "SMOKE" : "CLOUD BRIDGE SMOKE");
  return 0;
}
