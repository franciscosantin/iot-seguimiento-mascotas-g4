// Pruebas de integracion de Unit con RadioSim y BleSim: el recorrido completo
// collar -> radio -> enlace -> BLE y app -> puente -> radio -> collar -> app.
#include <string.h>
#include <unity.h>

#include "../vectors/lora_vectors.h"
#include "ble_sim.h"
#include "bytes.h"
#include "crc16.h"
#include "radio_sim.h"
#include "raw_frame.h"
#include "unit.h"

using namespace ob;

void setUp(void) {}
void tearDown(void) {}

// ---- Banco de pruebas ----
struct Rig {
  RadioSim radio;
  BleSim ble;
  Unit unit;
  Rig() : unit(LORA_TEST_DEV_ID, &radio, &ble, 100) {}
};

static Telemetry tel(uint16_t seq, uint8_t flags = 0x06) {  // 3D + escucha continua
  Telemetry t;
  memset(&t, 0, sizeof(t));
  t.seq = seq;
  t.flags = flags;
  t.lat_e6 = -34603722;
  t.lon_e6 = -58381592;
  t.battery_pct = 85;
  t.fix_age_s = 2;
  t.has_fw_version = true;  // por defecto el collar informa su version: la unidad no necesita pedirla
  t.fw_major = 1;
  return t;
}

// Telemetria de un collar que NO informa su version (la unidad debe pedirla).
static Telemetry tel_nofw(uint16_t seq, uint8_t flags = 0x06) {
  Telemetry t = tel(seq, flags);
  t.has_fw_version = false;
  t.fw_major = 0;
  return t;
}

// ---- El "collar" (lo que llega por radio) ----
static void collar_sends(Rig& r, const Telemetry& t) {
  uint8_t b[kMaxFrameLen];
  const size_t n = encode_telemetry(LORA_TEST_DEV_ID, t, b, sizeof(b));
  TEST_ASSERT_TRUE(n > 0);
  r.radio.feed(b, n);
}

static void collar_acks(Rig& r, uint8_t cmd_id, uint8_t code, uint8_t result) {
  uint8_t b[kMaxFrameLen];
  const Ack a = {cmd_id, code, result};
  const size_t n = encode_ack(LORA_TEST_DEV_ID, a, b, sizeof(b));
  TEST_ASSERT_TRUE(n > 0);
  r.radio.feed(b, n);
}

// Un collar "mas nuevo" podria mandar un RESULT que no conocemos. encode_ack se
// niega a producirlo (al enviar somos estrictos), asi que se arma a mano.
static void collar_acks_any_result(Rig& r, uint8_t cmd_id, uint8_t code, uint8_t result) {
  uint8_t b[kMaxFrameLen];
  const Ack a = {cmd_id, code, kAckOk};
  const size_t n = encode_ack(LORA_TEST_DEV_ID, a, b, sizeof(b));
  TEST_ASSERT_TRUE(n > 0);
  b[9] = result;
  wr_be16(b + n - 2, crc16_ccitt_false(b + 2, n - 4));
  r.radio.feed(b, n);
}

// ---- Lo que la unidad transmitio ----
static bool unit_sent_command(Rig& r, Command* out) {
  uint8_t b[kMaxFrameLen];
  size_t n = 0;
  if (!r.radio.take_sent(b, sizeof(b), &n)) return false;
  Frame f;
  if (decode_frame(b, n, LORA_TEST_DEV_ID, &f) != DecodeStatus::Ok) return false;
  if (f.type != FrameType::Command) return false;
  *out = f.command;
  return true;
}

// ---- La "app" ----
static void app_writes(Rig& r, uint16_t id, uint8_t opcode, uint16_t arg) {
  uint8_t w[kBleCommandLen];
  wr_le16(w, id);
  w[2] = opcode;
  wr_le16(w + 3, arg);
  TEST_ASSERT_TRUE(r.ble.write_command(w, sizeof(w)));
}

static bool app_gets_ack(Rig& r, uint16_t* id, uint8_t* result) {
  uint8_t b[kBleAckLen];
  if (!r.ble.take_ack(b)) return false;
  BleAck a;
  a.cmd_id = rd_le16(b);
  a.result = b[2];
  *id = a.cmd_id;
  *result = a.result;
  return true;
}

static BleStatus status_of(Rig& r) {
  BleStatus s;
  TEST_ASSERT_TRUE(ble_decode_status(r.ble.status_value(), kBleStatusLen, &s));
  return s;
}

static BleLocation location_of(Rig& r) {
  BleLocation l;
  TEST_ASSERT_TRUE(ble_decode_location(r.ble.location_value(), kBleLocationLen, &l));
  return l;
}

// =====================================================================
// 1. Arranque
// =====================================================================
static void test_first_tick_publishes_valid_initial_values(void) {
  Rig r;
  r.unit.tick(0);
  TEST_ASSERT_TRUE(r.ble.has_location());
  TEST_ASSERT_TRUE(r.ble.has_status());
  const BleLocation l = location_of(r);
  TEST_ASSERT_EQUAL_UINT8(0, l.fix);
  TEST_ASSERT_EQUAL_INT32(0, l.lat_e7);
  TEST_ASSERT_EQUAL_UINT16(kBleHdopUnknown, l.hdop_x100);
  const BleStatus s = status_of(r);
  TEST_ASSERT_EQUAL_UINT8(kBleBatteryUnknown, s.battery_pct);
  TEST_ASSERT_FALSE(s.collar_online);
  TEST_ASSERT_EQUAL_UINT16(kBleAgeMax, s.age_s);
  TEST_ASSERT_EQUAL_UINT16(0, s.seq);
}

// =====================================================================
// 2. Collar -> app
// =====================================================================
static void test_official_telemetry_reaches_ble_converted(void) {
  Rig r;
  r.ble.set_connected(true);
  r.radio.set_link_quality(-101, 5);
  r.unit.tick(0);
  r.radio.feed(kVecTelemetryBase, sizeof(kVecTelemetryBase));  // vector oficial
  r.unit.tick(1000);

  const BleLocation l = location_of(r);
  TEST_ASSERT_EQUAL_INT32(-346037220, l.lat_e7);  // x10^6 -> x10^7
  TEST_ASSERT_EQUAL_INT32(-583815920, l.lon_e7);
  TEST_ASSERT_EQUAL_UINT8(kBleFix3d, l.fix);      // FIX 2 (3D) LoRa -> 3 BLE
  TEST_ASSERT_EQUAL_UINT16(kBleHdopUnknown, l.hdop_x100);

  const BleStatus s = status_of(r);
  TEST_ASSERT_EQUAL_UINT8(85, s.battery_pct);
  TEST_ASSERT_EQUAL_INT(-101, s.rssi_dbm);
  TEST_ASSERT_EQUAL_INT(5, s.snr_db);
  TEST_ASSERT_TRUE(s.collar_online);
  TEST_ASSERT_EQUAL_UINT16(2, s.age_s);  // FIX_AGE 2 s, recien recibida
}

static void test_bytes_in_pieces_and_junk_are_recovered(void) {
  Rig r;
  r.unit.tick(0);
  uint8_t b[kMaxFrameLen];
  const size_t n = encode_telemetry(LORA_TEST_DEV_ID, tel(1), b, sizeof(b));
  const uint8_t junk[] = {0x00, 0xAA, 0x13, 0x55, 0xAA};  // incluye falsos SYNC
  r.radio.feed(junk, sizeof(junk));
  r.radio.feed(b, 10);
  r.unit.tick(1000);
  TEST_ASSERT_FALSE(r.unit.link().has_data());  // incompleta: todavia no
  r.radio.feed(b + 10, n - 10);
  r.unit.tick(1100);
  TEST_ASSERT_TRUE(r.unit.link().has_data());
  TEST_ASSERT_EQUAL_UINT32(1, r.unit.link().stats().accepted);
}

static void test_duplicate_telemetry_is_not_republished(void) {
  Rig r;
  r.unit.tick(0);
  collar_sends(r, tel(1));
  r.unit.tick(1000);
  const uint32_t loc = r.unit.stats().location_published;
  const uint32_t st = r.unit.stats().status_published;
  collar_sends(r, tel(1));  // el mismo SEQ otra vez
  r.unit.tick(2000);
  TEST_ASSERT_EQUAL_UINT32(1, r.unit.link().stats().duplicates);
  TEST_ASSERT_EQUAL_UINT32(loc, r.unit.stats().location_published);
  TEST_ASSERT_EQUAL_UINT32(st, r.unit.stats().status_published);
}

static void test_bad_frames_create_no_data_and_do_not_prove_life(void) {
  Rig r;
  r.unit.tick(0);

  uint8_t b[kMaxFrameLen];
  size_t n = encode_telemetry(LORA_TEST_DEV_ID, tel(1), b, sizeof(b));
  b[10] ^= 0x01;  // CRC invalido
  r.radio.feed(b, n);

  n = encode_telemetry(0x0701, tel(2), b, sizeof(b));  // collar de OTRO grupo
  r.radio.feed(b, n);

  Command c;
  memset(&c, 0, sizeof(c));
  c.cmd_id = 1; c.cmd_code = kCmdFindMe; c.plen = 1; c.params[0] = 5;
  n = encode_command(LORA_TEST_DEV_ID, c, b, sizeof(b));  // un comando NO entra a la unidad
  r.radio.feed(b, n);

  r.unit.tick(1000);
  TEST_ASSERT_FALSE(r.unit.link().has_data());
  TEST_ASSERT_FALSE(r.unit.link().online());  // ninguna de las tres prueba que NUESTRO collar vive
  TEST_ASSERT_EQUAL_UINT32(1, r.unit.stats().rx_rejected);
  TEST_ASSERT_EQUAL_INT(DecodeStatus::WrongDevId, r.unit.stats().last_reject);
  TEST_ASSERT_EQUAL_UINT32(1, r.unit.stats().rx_ignored);
  TEST_ASSERT_TRUE(r.unit.stream().stats().bad_crc >= 1);
}

static void test_invalid_data_frame_proves_life_but_publishes_no_location(void) {
  Rig r;
  r.unit.tick(0);
  uint8_t b[kMaxFrameLen];
  const size_t n = raw_telemetry(b, LORA_TEST_DEV_ID, 1, 0x03, 0, 0, 85, 2, nullptr, 0);  // FIX = 3
  r.radio.feed(b, n);
  r.unit.tick(1000);
  TEST_ASSERT_TRUE(r.unit.link().online());
  TEST_ASSERT_FALSE(r.unit.link().has_data());
  TEST_ASSERT_EQUAL_UINT32(1, r.unit.stats().location_published);  // solo la inicial
  TEST_ASSERT_EQUAL_UINT8(0, location_of(r).fix);
  TEST_ASSERT_TRUE(status_of(r).collar_online);
}

// =====================================================================
// 3. App -> collar -> app (la regla central: solo el ACK real confirma)
// =====================================================================
static void test_find_me_is_confirmed_only_by_the_real_collar_ack(void) {
  Rig r;
  r.ble.set_connected(true);
  r.unit.tick(0);
  collar_sends(r, tel(1));
  r.unit.tick(1000);

  app_writes(r, 7, kBleOpFindMe, 10);
  r.unit.tick(2000);

  Command c;
  TEST_ASSERT_TRUE(unit_sent_command(r, &c));
  TEST_ASSERT_EQUAL_UINT8(kCmdFindMe, c.cmd_code);  // opcode BLE 1 -> LoRa 0x02
  TEST_ASSERT_EQUAL_UINT8(1, c.plen);
  TEST_ASSERT_EQUAL_UINT8(10, c.params[0]);

  // Sin ACK del collar la app NO recibe nada: nunca un "ok" optimista.
  TEST_ASSERT_EQUAL_UINT8(0, r.ble.acks_pending());
  r.unit.tick(2100);
  TEST_ASSERT_EQUAL_UINT8(0, r.ble.acks_pending());

  collar_acks(r, c.cmd_id, kCmdFindMe, kAckOk);
  r.unit.tick(2200);
  uint16_t id = 0;
  uint8_t result = 99;
  TEST_ASSERT_TRUE(app_gets_ack(r, &id, &result));
  TEST_ASSERT_EQUAL_UINT16(7, id);  // la app recibe SU cmd_id, no el de LoRa
  TEST_ASSERT_EQUAL_UINT8(kBleResultOk, result);
  TEST_ASSERT_EQUAL_UINT8(0, r.unit.bridge().pending());
}

static void test_collar_error_reaches_the_app_as_result_2(void) {
  Rig r;
  r.ble.set_connected(true);
  r.unit.tick(0);
  collar_sends(r, tel(1));
  r.unit.tick(1000);
  app_writes(r, 8, kBleOpFindMe, 10);
  r.unit.tick(2000);
  Command c;
  TEST_ASSERT_TRUE(unit_sent_command(r, &c));
  collar_acks(r, c.cmd_id, kCmdFindMe, kAckInvalidParam);
  r.unit.tick(2100);
  uint16_t id;
  uint8_t result;
  TEST_ASSERT_TRUE(app_gets_ack(r, &id, &result));
  TEST_ASSERT_EQUAL_UINT16(8, id);
  TEST_ASSERT_EQUAL_UINT8(kBleResultUnsupported, result);
}

static void test_unknown_collar_result_reaches_the_app_as_error_never_ok(void) {
  Rig r;
  r.ble.set_connected(true);
  r.unit.tick(0);
  collar_sends(r, tel(1));
  r.unit.tick(1000);
  app_writes(r, 13, kBleOpFindMe, 10);
  r.unit.tick(2000);
  Command c;
  TEST_ASSERT_TRUE(unit_sent_command(r, &c));
  collar_acks_any_result(r, c.cmd_id, kCmdFindMe, 0x7F);  // resultado que no existe
  r.unit.tick(2100);
  uint16_t id;
  uint8_t result = 99;
  TEST_ASSERT_TRUE(app_gets_ack(r, &id, &result));
  TEST_ASSERT_EQUAL_UINT16(13, id);
  TEST_ASSERT_EQUAL_UINT8(kBleResultUnsupported, result);
}

static void test_silent_collar_ends_in_result_3_not_pending_forever(void) {
  Rig r;
  r.ble.set_connected(true);
  r.unit.tick(0);
  collar_sends(r, tel(1));
  r.unit.tick(1000);
  app_writes(r, 9, kBleOpFindMe, 10);
  uint16_t id = 0;
  uint8_t result = 99;
  bool got = false;
  for (uint32_t t = 2000; t <= 10000 && !got; t += 500) {
    r.unit.tick(t);
    got = app_gets_ack(r, &id, &result);
  }
  TEST_ASSERT_TRUE(got);
  TEST_ASSERT_EQUAL_UINT16(9, id);
  TEST_ASSERT_EQUAL_UINT8(kBleResultNoResponse, result);
  TEST_ASSERT_EQUAL_UINT32(4, r.radio.sent_total());  // 1 envio + 3 reintentos, no mas
  TEST_ASSERT_EQUAL_UINT8(0, r.unit.bridge().pending());
}

static void test_radio_failure_still_ends_in_result_3(void) {
  Rig r;
  r.ble.set_connected(true);
  r.unit.tick(0);
  collar_sends(r, tel(1));
  r.unit.tick(1000);
  r.radio.set_send_fails(true);  // la radio no acepta nada
  app_writes(r, 10, kBleOpFindMe, 10);
  uint16_t id = 0;
  uint8_t result = 99;
  bool got = false;
  for (uint32_t t = 2000; t <= 10000 && !got; t += 500) {
    r.unit.tick(t);
    got = app_gets_ack(r, &id, &result);
  }
  TEST_ASSERT_TRUE(got);
  TEST_ASSERT_EQUAL_UINT8(kBleResultNoResponse, result);
  TEST_ASSERT_TRUE(r.unit.stats().radio_tx_failed >= 1);
}

static void test_power_save_collar_gets_the_command_after_its_next_telemetry(void) {
  Rig r;
  r.ble.set_connected(true);
  r.unit.tick(0);
  collar_sends(r, tel(1, 0x0A));  // 3D + ahorro, SIN escucha continua
  r.unit.tick(1000);
  app_writes(r, 11, kBleOpFindMe, 10);
  for (uint32_t t = 2000; t <= 15000; t += 1000) r.unit.tick(t);
  TEST_ASSERT_EQUAL_UINT32(0, r.radio.sent_total());  // el collar esta "dormido": no se transmite al vacio
  TEST_ASSERT_EQUAL_UINT8(0, r.ble.acks_pending());

  collar_sends(r, tel(2, 0x0A));  // abre su ventana de escucha
  r.unit.tick(16000);
  Command c;
  TEST_ASSERT_TRUE(unit_sent_command(r, &c));  // sale en la MISMA vuelta en que llego la telemetria
  collar_acks(r, c.cmd_id, kCmdFindMe, kAckOk);
  r.unit.tick(16100);
  uint16_t id;
  uint8_t result = 99;
  TEST_ASSERT_TRUE(app_gets_ack(r, &id, &result));
  TEST_ASSERT_EQUAL_UINT16(11, id);
  TEST_ASSERT_EQUAL_UINT8(kBleResultOk, result);
}

static void test_confirmed_set_interval_updates_the_offline_timeout(void) {
  Rig r;
  r.ble.set_connected(true);
  r.unit.tick(0);
  collar_sends(r, tel(1));
  r.unit.tick(1000);
  TEST_ASSERT_EQUAL_UINT32(60, r.unit.link().offline_timeout_s());
  app_writes(r, 12, kBleOpSetInterval, 100);
  r.unit.tick(2000);
  Command c;
  TEST_ASSERT_TRUE(unit_sent_command(r, &c));
  TEST_ASSERT_EQUAL_UINT8(kCmdSetInterval, c.cmd_code);
  TEST_ASSERT_EQUAL_UINT16(100, rd_be16(c.params));  // en LoRa va big-endian
  TEST_ASSERT_EQUAL_UINT32(60, r.unit.link().offline_timeout_s());  // sin ACK no cambia
  collar_acks(r, c.cmd_id, kCmdSetInterval, kAckOk);
  r.unit.tick(2100);
  TEST_ASSERT_EQUAL_UINT32(230, r.unit.link().offline_timeout_s());  // 2 x 100 + 30
}

static void test_ack_for_unknown_command_is_ignored_but_proves_life(void) {
  Rig r;
  r.unit.tick(0);
  collar_acks(r, 55, kCmdFindMe, kAckOk);  // nadie pregunto por esto
  r.unit.tick(1000);
  TEST_ASSERT_EQUAL_UINT32(1, r.unit.bridge().stats().stale_acks);
  TEST_ASSERT_EQUAL_UINT8(0, r.ble.acks_pending());
  TEST_ASSERT_TRUE(r.unit.link().online());
  TEST_ASSERT_FALSE(r.unit.link().has_data());  // un ACK no inventa una ubicacion
}

// =====================================================================
// 4. Entrada no confiable desde BLE
// =====================================================================
static void test_malformed_ble_writes_never_execute_anything(void) {
  Rig r;
  r.ble.set_connected(true);
  r.unit.tick(0);
  uint16_t id;
  uint8_t result;

  const uint8_t short3[3] = {5, 0, 1};  // largo 3: trae cmd_id, se le contesta
  r.ble.write_command(short3, sizeof(short3));
  r.unit.tick(1000);
  TEST_ASSERT_TRUE(app_gets_ack(r, &id, &result));
  TEST_ASSERT_EQUAL_UINT16(5, id);
  TEST_ASSERT_EQUAL_UINT8(kBleResultUnsupported, result);

  const uint8_t one[1] = {5};  // largo 1: ni cmd_id, no hay a quien contestar
  r.ble.write_command(one, sizeof(one));
  r.unit.tick(1100);
  TEST_ASSERT_FALSE(app_gets_ack(r, &id, &result));

  const uint8_t long6[6] = {1, 0, 1, 10, 0, 0};  // largo 6
  r.ble.write_command(long6, sizeof(long6));
  r.unit.tick(1200);
  TEST_ASSERT_TRUE(app_gets_ack(r, &id, &result));
  TEST_ASSERT_EQUAL_UINT16(1, id);
  TEST_ASSERT_EQUAL_UINT8(kBleResultUnsupported, result);

  TEST_ASSERT_EQUAL_UINT32(3, r.unit.stats().ble_bad_writes);
  TEST_ASSERT_EQUAL_UINT32(0, r.radio.sent_total());  // nada salio por radio
  TEST_ASSERT_EQUAL_UINT8(0, r.unit.bridge().pending());
}

static void test_unknown_opcode_and_out_of_range_args_are_rejected_without_radio(void) {
  Rig r;
  r.ble.set_connected(true);
  r.unit.tick(0);
  uint16_t id;
  uint8_t result;

  app_writes(r, 2, 9, 1);  // opcode inexistente
  r.unit.tick(1000);
  TEST_ASSERT_TRUE(app_gets_ack(r, &id, &result));
  TEST_ASSERT_EQUAL_UINT16(2, id);
  TEST_ASSERT_EQUAL_UINT8(kBleResultUnsupported, result);

  app_writes(r, 3, kBleOpFindMe, 61);  // find_me > 60
  r.unit.tick(1100);
  TEST_ASSERT_TRUE(app_gets_ack(r, &id, &result));
  TEST_ASSERT_EQUAL_UINT8(kBleResultUnsupported, result);

  app_writes(r, 4, kBleOpSetInterval, 4);  // set_interval < 5
  r.unit.tick(1200);
  TEST_ASSERT_TRUE(app_gets_ack(r, &id, &result));
  TEST_ASSERT_EQUAL_UINT8(kBleResultUnsupported, result);

  TEST_ASSERT_EQUAL_UINT32(0, r.radio.sent_total());
}

static void test_empty_write_does_not_block_the_next_one(void) {
  Rig r;
  r.ble.set_connected(true);
  r.unit.tick(0);
  collar_sends(r, tel(1));
  r.unit.tick(1000);
  const uint8_t dummy = 0;
  r.ble.write_command(&dummy, 0);  // escritura vacia
  app_writes(r, 6, kBleOpFindMe, 10);
  r.unit.tick(2000);
  r.unit.tick(2100);  // a lo sumo una vuelta mas
  Command c;
  TEST_ASSERT_TRUE(unit_sent_command(r, &c));
}

// =====================================================================
// 5. Conexion de la app y refresco
// =====================================================================
static void test_connecting_republishes_last_known_values(void) {
  Rig r;
  r.unit.tick(0);  // sin app
  collar_sends(r, tel(1));
  r.unit.tick(1000);
  TEST_ASSERT_EQUAL_UINT32(0, r.ble.location_notifies());  // sin app nadie fue notificado

  r.ble.set_connected(true);
  r.unit.tick(31000);  // 30 s despues
  TEST_ASSERT_EQUAL_UINT32(1, r.ble.location_notifies());  // "enviar enseguida el ultimo valor"
  TEST_ASSERT_EQUAL_UINT32(1, r.ble.status_notifies());    // una sola vez, sin duplicar el refresco
  TEST_ASSERT_EQUAL_INT32(-346037220, location_of(r).lat_e7);
  TEST_ASSERT_EQUAL_UINT16(32, status_of(r).age_s);  // 2 s de FIX_AGE + 30 s transcurridos
}

static void test_periodic_status_refresh_only_while_connected(void) {
  Rig r;  // sin app
  r.unit.tick(0);
  for (uint32_t t = 5000; t <= 100000; t += 5000) r.unit.tick(t);
  TEST_ASSERT_EQUAL_UINT32(0, r.ble.status_notifies());   // nada periodico sin nadie escuchando
  TEST_ASSERT_EQUAL_UINT32(1, r.unit.stats().status_published);  // solo el inicial

  Rig c;  // con app
  c.ble.set_connected(true);
  c.unit.tick(0);
  TEST_ASSERT_EQUAL_UINT32(1, c.ble.status_notifies());
  c.unit.tick(9999);
  TEST_ASSERT_EQUAL_UINT32(1, c.ble.status_notifies());
  c.unit.tick(10000);
  TEST_ASSERT_EQUAL_UINT32(2, c.ble.status_notifies());
  c.unit.tick(20000);
  TEST_ASSERT_EQUAL_UINT32(3, c.ble.status_notifies());
}

static void test_status_seq_is_an_own_monotonic_counter(void) {
  Rig r;
  r.ble.set_connected(true);
  r.unit.tick(0);
  TEST_ASSERT_EQUAL_UINT16(0, status_of(r).seq);
  collar_sends(r, tel(1));
  r.unit.tick(1000);
  TEST_ASSERT_EQUAL_UINT16(1, status_of(r).seq);

  Telemetry reboot = tel(0, 0x16);  // el collar se reinicio: su SEQ vuelve a 0
  reboot.has_fw_version = true;
  reboot.fw_major = 1;
  collar_sends(r, reboot);
  r.unit.tick(2000);
  TEST_ASSERT_EQUAL_UINT16(2, status_of(r).seq);  // la nube no ve ningun retroceso

  collar_sends(r, tel(1));
  r.unit.tick(3000);
  TEST_ASSERT_EQUAL_UINT16(3, status_of(r).seq);
}

// =====================================================================
// 6. Online / offline (los poll() se llaman desde tick())
// =====================================================================
static void test_collar_goes_offline_and_back_online(void) {
  Rig r;
  r.ble.set_connected(true);
  r.unit.tick(0);
  collar_sends(r, tel(1));
  r.unit.tick(1000);
  TEST_ASSERT_TRUE(status_of(r).collar_online);

  r.unit.tick(30000);
  r.unit.tick(60999);
  TEST_ASSERT_TRUE(r.unit.link().online());
  r.unit.tick(61000);  // 60 s sin tramas validas
  TEST_ASSERT_FALSE(r.unit.link().online());
  TEST_ASSERT_FALSE(status_of(r).collar_online);  // y la app se entero

  collar_sends(r, tel(2));
  r.unit.tick(70000);
  TEST_ASSERT_TRUE(r.unit.link().online());
  TEST_ASSERT_TRUE(status_of(r).collar_online);
}

static void test_whole_flow_survives_millis_wraparound(void) {
  Rig r;
  r.ble.set_connected(true);
  const uint32_t t0 = 0xFFFFFC00u;  // 1024 ms antes de que millis() de la vuelta
  r.unit.tick(t0);
  collar_sends(r, tel(1));
  r.unit.tick(t0 + 500u);
  app_writes(r, 3, kBleOpFindMe, 10);
  r.unit.tick(t0 + 800u);
  Command c;
  TEST_ASSERT_TRUE(unit_sent_command(r, &c));
  collar_acks(r, c.cmd_id, kCmdFindMe, kAckOk);
  r.unit.tick(t0 + 1500u);  // ya del otro lado de la vuelta
  uint16_t id;
  uint8_t result = 99;
  TEST_ASSERT_TRUE(app_gets_ack(r, &id, &result));
  TEST_ASSERT_EQUAL_UINT8(kBleResultOk, result);

  r.unit.tick(t0 + 500u + 59999u);
  TEST_ASSERT_TRUE(r.unit.link().online());
  r.unit.tick(t0 + 1500u + 60000u);
  TEST_ASSERT_FALSE(r.unit.link().online());
}

// =====================================================================
// 7. Robustez: caos al azar durante mucho tiempo (corre con ASan/UBSan)
// =====================================================================
static uint32_t lcg_state = 987654;
static uint32_t rnd32(void) {
  lcg_state = lcg_state * 1664525u + 1013904223u;
  return lcg_state;
}

static void test_random_chaos_never_breaks_invariants(void) {
  Rig r;
  uint32_t now = 0xFFFF8000u;  // empieza cerca de la vuelta de millis()
  uint16_t seq = 0;
  for (int i = 0; i < 30000; ++i) {
    now += rnd32() % 25000u;
    switch (rnd32() % 8) {
      case 0: {  // basura por la radio
        uint8_t junk[70];
        const size_t n = rnd32() % 71u;
        for (size_t k = 0; k < n; ++k) junk[k] = static_cast<uint8_t>(rnd32());
        r.radio.feed(junk, n);
        break;
      }
      case 1: {  // telemetria con flags y datos al azar (algunas invalidas)
        Telemetry t = tel(seq = static_cast<uint16_t>(seq + 1 + rnd32() % 3), static_cast<uint8_t>(rnd32()));
        t.battery_pct = static_cast<uint8_t>(rnd32());
        t.lat_e6 = static_cast<int32_t>(rnd32());
        t.lon_e6 = static_cast<int32_t>(rnd32());
        uint8_t b[kMaxFrameLen];
        const size_t n = raw_telemetry(b, LORA_TEST_DEV_ID, t.seq, t.flags, t.lat_e6, t.lon_e6,
                                       t.battery_pct, 2, nullptr, 0);
        r.radio.feed(b, n);
        break;
      }
      case 2:  // telemetria valida
        collar_sends(r, tel(seq = static_cast<uint16_t>(seq + 1), (rnd32() & 1) ? 0x06 : 0x0A));
        break;
      case 3:  // ACK al azar
        collar_acks_any_result(r, static_cast<uint8_t>(rnd32()), static_cast<uint8_t>(rnd32() % 4),
                               static_cast<uint8_t>(rnd32() % 6));
        break;
      case 4: {  // escritura BLE al azar (a veces valida, a veces basura)
        uint8_t w[8];
        const size_t n = rnd32() % 9u;
        for (size_t k = 0; k < n; ++k) w[k] = static_cast<uint8_t>(rnd32());
        if (n == 5 && (rnd32() & 1)) {
          w[2] = static_cast<uint8_t>(1 + rnd32() % 2);
          wr_le16(w + 3, static_cast<uint16_t>(rnd32() % 4000u));
        }
        r.ble.write_command(w, n);
        break;
      }
      case 5: r.ble.set_connected((rnd32() & 3) != 0); break;
      case 6: r.radio.set_send_fails((rnd32() & 7) == 0); break;
      default: break;
    }
    r.unit.tick(now);

    // Invariantes
    TEST_ASSERT_TRUE(r.unit.bridge().pending() <= kBridgeQueueSize);
    TEST_ASSERT_TRUE(r.unit.link().offline_timeout_s() >= kOfflineMinS);
    uint8_t ack[kBleAckLen];
    while (r.ble.take_ack(ack)) TEST_ASSERT_TRUE(ack[2] <= kBleResultNoResponse);  // solo 0..3
    // TODO lo que la unidad transmite es una trama de comando valida y bien formada.
    uint8_t sent[kMaxFrameLen];
    size_t n = 0;
    while (r.radio.take_sent(sent, sizeof(sent), &n)) {
      Frame f;
      TEST_ASSERT_EQUAL_INT(DecodeStatus::Ok, decode_frame(sent, n, LORA_TEST_DEV_ID, &f));
      TEST_ASSERT_EQUAL_UINT8(FrameType::Command, f.type);
    }
  }
}

static void test_radio_tx_ok_and_failure_streak_are_counted(void) {
  Rig r;
  r.ble.set_connected(true);
  collar_sends(r, tel(1));                  // collar con escucha continua: se transmite de inmediato
  r.unit.tick(1000);
  r.radio.set_send_fails(true);
  const uint8_t cmd[5] = {1, 0, kBleOpFindMe, 10, 0};
  r.ble.write_command(cmd, sizeof(cmd));
  for (uint32_t t = 2000; t < 6000; t += 100) r.unit.tick(t);   // reintenta y falla
  TEST_ASSERT_TRUE(r.unit.stats().radio_tx_fail_streak >= 2);
  TEST_ASSERT_EQUAL_UINT32(0, r.unit.stats().radio_tx_ok);
  TEST_ASSERT_EQUAL_UINT32(r.unit.stats().radio_tx_failed, r.unit.stats().radio_tx_fail_streak);

  r.radio.set_send_fails(false);                                 // un envio bueno corta la racha
  const uint8_t cmd2[5] = {2, 0, kBleOpFindMe, 5, 0};
  r.ble.write_command(cmd2, sizeof(cmd2));
  for (uint32_t t = 6000; t < 8000; t += 100) r.unit.tick(t);
  TEST_ASSERT_TRUE(r.unit.stats().radio_tx_ok >= 1);
  TEST_ASSERT_EQUAL_UINT32(0, r.unit.stats().radio_tx_fail_streak);
  TEST_ASSERT_TRUE(r.unit.stats().radio_tx_failed >= 2);         // el total no se borra
}

// =====================================================================
// REQUEST_TELEMETRY propio
// =====================================================================
static bool take_frame(Rig& r, Frame* f) {
  uint8_t b[kMaxFrameLen];
  size_t n = 0;
  if (!r.radio.take_sent(b, sizeof(b), &n)) return false;
  return decode_frame(b, n, LORA_TEST_DEV_ID, f) == DecodeStatus::Ok;
}

static void test_unit_requests_telemetry_when_the_collar_fw_is_unknown(void) {
  Rig r;
  collar_sends(r, tel_nofw(1));
  r.unit.tick(1000);
  Frame f;
  TEST_ASSERT_TRUE(take_frame(r, &f));
  TEST_ASSERT_EQUAL_UINT8(FrameType::Command, f.type);
  TEST_ASSERT_EQUAL_UINT8(kCmdRequestTelemetry, f.command.cmd_code);
  TEST_ASSERT_EQUAL_UINT8(0, f.command.plen);
  TEST_ASSERT_EQUAL_UINT32(1, r.unit.stats().telemetry_requests_sent);
  TEST_ASSERT_FALSE(take_frame(r, &f));   // una sola
}

static void test_no_request_when_the_fw_is_already_known(void) {
  Rig r;
  collar_sends(r, tel(1));                // trae FW_VERSION
  r.unit.tick(1000);
  Frame f;
  TEST_ASSERT_FALSE(take_frame(r, &f));
  TEST_ASSERT_EQUAL_UINT32(0, r.unit.stats().telemetry_requests_sent);
}

static void test_request_is_retried_with_spacing_and_capped(void) {
  Rig r;
  uint32_t now = 1000;
  uint16_t seq = 1;
  // el collar nunca informa su version: se pide, se espera, se pide... hasta el tope
  for (int i = 0; i < 20; ++i) {
    collar_sends(r, tel_nofw(seq++));
    r.unit.tick(now);
    now += 10000;                           // una telemetria cada 10 s
  }
  TEST_ASSERT_EQUAL_UINT32(kMaxFwRequests, r.unit.stats().telemetry_requests_sent);
  // separados: 30 s entre pedidos (telemetria cada 10 s -> un pedido cada 3-4 telemetrias)
  Frame f;
  uint32_t seen = 0;
  while (take_frame(r, &f)) ++seen;
  TEST_ASSERT_EQUAL_UINT32(kMaxFwRequests, seen);
}

static void test_request_is_not_sent_before_the_retry_interval(void) {
  Rig r;
  collar_sends(r, tel_nofw(1));
  r.unit.tick(1000);
  collar_sends(r, tel_nofw(2));
  r.unit.tick(1000 + kFwRequestRetryMs - 1);
  TEST_ASSERT_EQUAL_UINT32(1, r.unit.stats().telemetry_requests_sent);
  collar_sends(r, tel_nofw(3));
  r.unit.tick(1000 + kFwRequestRetryMs);
  TEST_ASSERT_EQUAL_UINT32(2, r.unit.stats().telemetry_requests_sent);
}

static void test_learning_the_fw_stops_the_requests(void) {
  Rig r;
  collar_sends(r, tel_nofw(1));
  r.unit.tick(1000);
  Telemetry answer = tel(2);                // la respuesta trae FW_VERSION
  answer.fw_major = 2; answer.fw_minor = 1; answer.fw_patch = 7;
  collar_sends(r, answer);
  r.unit.tick(2000);
  uint8_t fw[3] = {0, 0, 0};
  TEST_ASSERT_TRUE(r.unit.link().fw_version(fw));
  TEST_ASSERT_EQUAL_UINT8(2, fw[0]);
  collar_sends(r, tel_nofw(3));             // ya no hace falta pedir
  r.unit.tick(2000 + 10 * kFwRequestRetryMs);
  TEST_ASSERT_EQUAL_UINT32(1, r.unit.stats().telemetry_requests_sent);
}

static void test_ack_of_our_request_never_reaches_the_app_or_the_bridge(void) {
  Rig r;
  r.ble.set_connected(true);
  collar_sends(r, tel_nofw(1));
  r.unit.tick(1000);
  Frame f;
  TEST_ASSERT_TRUE(take_frame(r, &f));
  collar_acks(r, f.command.cmd_id, kCmdRequestTelemetry, kAckOk);
  r.unit.tick(1100);
  TEST_ASSERT_EQUAL_UINT32(1, r.unit.stats().telemetry_requests_acked);
  TEST_ASSERT_EQUAL_UINT32(0, r.unit.bridge().stats().stale_acks);  // no ensucia los contadores del puente
  uint16_t id; uint8_t result;
  TEST_ASSERT_FALSE(app_gets_ack(r, &id, &result));                 // y la app no recibe nada
}

static void test_request_does_not_steal_the_ack_of_an_app_command(void) {
  Rig r;
  r.ble.set_connected(true);
  collar_sends(r, tel_nofw(1));
  r.unit.tick(1000);
  Frame req;
  TEST_ASSERT_TRUE(take_frame(r, &req));
  app_writes(r, 9, kBleOpFindMe, 10);
  r.unit.tick(1100);
  Frame cmd;
  TEST_ASSERT_TRUE(take_frame(r, &cmd));
  TEST_ASSERT_TRUE(cmd.command.cmd_id != req.command.cmd_id);       // CMD_ID distintos
  collar_acks(r, cmd.command.cmd_id, kCmdFindMe, kAckOk);
  r.unit.tick(1200);
  uint16_t id = 0; uint8_t result = 9;
  TEST_ASSERT_TRUE(app_gets_ack(r, &id, &result));
  TEST_ASSERT_EQUAL_UINT16(9, id);
  TEST_ASSERT_EQUAL_UINT8(0, result);
}

static void test_no_request_for_invalid_or_duplicate_telemetry(void) {
  Rig r;
  uint8_t b[kMaxFrameLen];
  // CRC valido pero bits reservados en 1: se rechaza y no justifica gastar el canal
  const size_t n = raw_telemetry(b, LORA_TEST_DEV_ID, 1, 0xE6, -34603722, -58381592, 85, 2, nullptr, 0);
  r.radio.feed(b, n);
  r.unit.tick(1000);
  TEST_ASSERT_EQUAL_UINT32(0, r.unit.stats().telemetry_requests_sent);
  collar_sends(r, tel_nofw(5));
  r.unit.tick(2000);
  TEST_ASSERT_EQUAL_UINT32(1, r.unit.stats().telemetry_requests_sent);
  collar_sends(r, tel_nofw(5));            // duplicada
  r.unit.tick(2000 + kFwRequestRetryMs + 1);
  TEST_ASSERT_EQUAL_UINT32(1, r.unit.stats().telemetry_requests_sent);
}

static void test_a_failing_radio_does_not_make_the_unit_retry_requests_endlessly(void) {
  Rig r;
  r.radio.set_send_fails(true);
  uint32_t now = 1000;
  for (uint16_t i = 1; i < 50; ++i) {
    collar_sends(r, tel_nofw(i));
    r.unit.tick(now);
    now += 5000;
  }
  TEST_ASSERT_TRUE(r.unit.stats().telemetry_requests_sent <= kMaxFwRequests);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_first_tick_publishes_valid_initial_values);
  RUN_TEST(test_official_telemetry_reaches_ble_converted);
  RUN_TEST(test_bytes_in_pieces_and_junk_are_recovered);
  RUN_TEST(test_duplicate_telemetry_is_not_republished);
  RUN_TEST(test_bad_frames_create_no_data_and_do_not_prove_life);
  RUN_TEST(test_invalid_data_frame_proves_life_but_publishes_no_location);
  RUN_TEST(test_find_me_is_confirmed_only_by_the_real_collar_ack);
  RUN_TEST(test_collar_error_reaches_the_app_as_result_2);
  RUN_TEST(test_unknown_collar_result_reaches_the_app_as_error_never_ok);
  RUN_TEST(test_silent_collar_ends_in_result_3_not_pending_forever);
  RUN_TEST(test_radio_failure_still_ends_in_result_3);
  RUN_TEST(test_power_save_collar_gets_the_command_after_its_next_telemetry);
  RUN_TEST(test_confirmed_set_interval_updates_the_offline_timeout);
  RUN_TEST(test_ack_for_unknown_command_is_ignored_but_proves_life);
  RUN_TEST(test_malformed_ble_writes_never_execute_anything);
  RUN_TEST(test_unknown_opcode_and_out_of_range_args_are_rejected_without_radio);
  RUN_TEST(test_empty_write_does_not_block_the_next_one);
  RUN_TEST(test_connecting_republishes_last_known_values);
  RUN_TEST(test_periodic_status_refresh_only_while_connected);
  RUN_TEST(test_status_seq_is_an_own_monotonic_counter);
  RUN_TEST(test_collar_goes_offline_and_back_online);
  RUN_TEST(test_whole_flow_survives_millis_wraparound);
  RUN_TEST(test_random_chaos_never_breaks_invariants);
  RUN_TEST(test_radio_tx_ok_and_failure_streak_are_counted);
  RUN_TEST(test_unit_requests_telemetry_when_the_collar_fw_is_unknown);
  RUN_TEST(test_no_request_when_the_fw_is_already_known);
  RUN_TEST(test_request_is_retried_with_spacing_and_capped);
  RUN_TEST(test_request_is_not_sent_before_the_retry_interval);
  RUN_TEST(test_learning_the_fw_stops_the_requests);
  RUN_TEST(test_ack_of_our_request_never_reaches_the_app_or_the_bridge);
  RUN_TEST(test_request_does_not_steal_the_ack_of_an_app_command);
  RUN_TEST(test_no_request_for_invalid_or_duplicate_telemetry);
  RUN_TEST(test_a_failing_radio_does_not_make_the_unit_retry_requests_endlessly);
  return UNITY_END();
}
