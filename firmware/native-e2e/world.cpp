#include "world.h"

#include <stdlib.h>

namespace ob {
namespace native_e2e {

World::World()
    : collar(nullptr), unit(nullptr), bridge(nullptr), battery(77), now(0), collar_to_unit(true),
      unit_to_collar(true), loss_pct(0) {
  gps.has_position = true;
  gps.is_3d = true;
  gps.lat_e6 = -34603722;
  gps.lon_e6 = -58381592;
  gps.age_ms = 0;
  boot_collar();
  boot_unit(100);
  app.set_connected(true);
}

World::~World() {
  delete collar;
  delete unit;
}

void World::boot_collar() {
  CollarConfig c;
  c.dev_id = kDev;
  c.fw_major = 1;
  c.fw_minor = 2;
  c.fw_patch = 3;
  c.default_interval_s = 10;
  c.jitter_pct = 10;
  c.ack_delay_ms = 50;
  delete collar;
  collar = new Collar(c, &collar_radio, 0xBEEF);
}

void World::boot_unit(uint8_t first_cmd_id) {
  delete unit;
  unit = new Unit(kDev, &unit_radio, &app, first_cmd_id);
}

void World::carry(RadioSim* from, RadioSim* to, bool up) {
  uint8_t b[kMaxFrameLen];
  size_t n = 0;
  while (from->take_sent(b, sizeof(b), &n)) {
    if (up && rand() % 100 >= loss_pct) to->feed(b, n);
  }
}

void World::run(uint32_t ms) {
  for (uint32_t t = 0; t < ms; t += 10) {
    now += 10;
    collar->tick(now, gps, battery);
    carry(&collar_radio, &unit_radio, collar_to_unit);
    unit->tick(now);
    carry(&unit_radio, &collar_radio, unit_to_collar);
    if (bridge != nullptr) bridge->tick(now);
  }
}

bool World::app_writes(uint16_t id, uint8_t opcode, uint16_t arg) {
  uint8_t w[kBleCommandLen];
  wr_le16(w, id);
  w[2] = opcode;
  wr_le16(w + 3, arg);
  return app.write_command(w, sizeof(w));
}

bool World::app_gets_ack(uint16_t* id, uint8_t* result) {
  uint8_t b[kBleAckLen];
  if (!app.take_ack(b)) return false;
  *id = rd_le16(b);
  *result = b[2];
  return true;
}

bool World::status(BleStatus* out) {
  return ble_decode_status(app.status_value(), kBleStatusLen, out);
}

bool World::location(BleLocation* out) {
  return ble_decode_location(app.location_value(), kBleLocationLen, out);
}

}  // namespace native_e2e
}  // namespace ob
