// Mundo nativo del harness punta a punta.
//
// Une el Collar real con la Unit real, dos RadioSim independientes y una app BLE simulada
// en un solo proceso. Sin Arduino, sin red y sin secretos.
//
// Esta es una copia PROPIA del harness, no un codigo compartido con
// firmware/dispositivo1/test/test_e2e_unit: ese suite se deja intacto como oraculo de
// regresion. La duplicacion es deliberada para que el mundo pueda crecer con el puente a
// la nube, el FakeCloud y la evidencia sin arrastrar al suite original.
//
// Los metodos que pueden fallar devuelven bool en lugar de usar Unity: el runner decide
// como reportar el fallo.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ble_codec.h"
#include "ble_sim.h"
#include "bytes.h"
#include "cloud_bridge.h"
#include "collar.h"
#include "radio_sim.h"
#include "unit.h"

namespace ob {
namespace native_e2e {

const uint16_t kDev = 0x0401;

struct World {
  RadioSim collar_radio;
  RadioSim unit_radio;
  BleSim app;
  Collar* collar;
  Unit* unit;
  CloudBridge* bridge;  // opcional, no propio: se tickea dentro del mismo loop
  GpsReading gps;
  uint8_t battery;
  uint32_t now;
  bool collar_to_unit;  // false = las tramas en ese sentido se pierden
  bool unit_to_collar;
  int loss_pct;  // perdida al azar en los dos sentidos

  World();
  ~World();

  World(const World&) = delete;
  World& operator=(const World&) = delete;

  void boot_collar();
  void boot_unit(uint8_t first_cmd_id);
  void carry(RadioSim* from, RadioSim* to, bool up);
  void run(uint32_t ms);

  bool app_writes(uint16_t id, uint8_t opcode, uint16_t arg);
  bool app_gets_ack(uint16_t* id, uint8_t* result);
  bool status(BleStatus* out);
  bool location(BleLocation* out);
};

}  // namespace native_e2e
}  // namespace ob
