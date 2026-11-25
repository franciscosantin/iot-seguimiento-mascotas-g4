#include "ble_codec.h"

#include <string.h>

#include "bytes.h"

namespace ob {

namespace {

// Rangos de coordenadas, en grados x 10^6 (escala de la trama LoRa)
const int32_t kMaxLat_e6 = 90000000;
const int32_t kMaxLon_e6 = 180000000;

// LoRa -> BLE: de x10^6 a x10^7. Se hace en 64 bits para no desbordar nunca.
int32_t e6_to_e7(int32_t v_e6) { return static_cast<int32_t>(static_cast<int64_t>(v_e6) * 10); }

}  // namespace

// ---------------------------------------------------------------------------
// LOCATION (16 bytes, little-endian)
//   0 int32 lat_e7 | 4 int32 lon_e7 | 8 u16 hdop_x100 | 10 u8 fix
//   11 u8 reservado (0) | 12 u32 ts
// ---------------------------------------------------------------------------
void ble_encode_location(const BleLocation& l, uint8_t out[kBleLocationLen]) {
  wr_le32(out + 0, static_cast<uint32_t>(l.lat_e7));
  wr_le32(out + 4, static_cast<uint32_t>(l.lon_e7));
  wr_le16(out + 8, l.hdop_x100);
  out[10] = l.fix;
  out[11] = 0;  // reservado
  wr_le32(out + 12, l.ts);
}

bool ble_decode_location(const uint8_t* data, size_t len, BleLocation* out) {
  if (data == nullptr || out == nullptr || len != kBleLocationLen) return false;
  out->lat_e7 = static_cast<int32_t>(rd_le32(data + 0));
  out->lon_e7 = static_cast<int32_t>(rd_le32(data + 4));
  out->hdop_x100 = rd_le16(data + 8);
  out->fix = data[10];
  out->ts = rd_le32(data + 12);
  return true;
}

// ---------------------------------------------------------------------------
// STATUS (8 bytes, little-endian)
//   0 u8 bateria | 1 i8 rssi | 2 i8 snr | 3 u8 flags (bit0=online)
//   4 u16 seq | 6 u16 age_s
// ---------------------------------------------------------------------------
void ble_encode_status(const BleStatus& s, uint8_t out[kBleStatusLen]) {
  out[0] = s.battery_pct;
  out[1] = static_cast<uint8_t>(s.rssi_dbm);
  out[2] = static_cast<uint8_t>(s.snr_db);
  out[3] = s.collar_online ? kBleFlagCollarOnline : 0;
  wr_le16(out + 4, s.seq);
  wr_le16(out + 6, s.age_s);
}

bool ble_decode_status(const uint8_t* data, size_t len, BleStatus* out) {
  if (data == nullptr || out == nullptr || len != kBleStatusLen) return false;
  out->battery_pct = data[0];
  out->rssi_dbm = static_cast<int8_t>(data[1]);
  out->snr_db = static_cast<int8_t>(data[2]);
  out->collar_online = (data[3] & kBleFlagCollarOnline) != 0;
  out->seq = rd_le16(data + 4);
  out->age_s = rd_le16(data + 6);
  return true;
}

// ---------------------------------------------------------------------------
// COMMAND (5 bytes, la escribe la app) y COMMAND_ACK (3 bytes)
//   COMMAND:     0 u16 cmd_id | 2 u8 opcode | 3 u16 arg
//   COMMAND_ACK: 0 u16 cmd_id | 2 u8 result
// ---------------------------------------------------------------------------
bool ble_decode_command(const uint8_t* data, size_t len, BleCommand* out) {
  // Entrada no confiable: se exige el largo EXACTO antes de leer nada.
  if (data == nullptr || out == nullptr || len != kBleCommandLen) return false;
  out->cmd_id = rd_le16(data + 0);
  out->opcode = data[2];
  out->arg = rd_le16(data + 3);
  return true;
}

uint8_t ble_validate_command(const BleCommand& c) {
  switch (c.opcode) {
    case kBleOpFindMe:
      return (c.arg <= kFindMeMaxSeconds) ? kBleResultOk : kBleResultUnsupported;
    case kBleOpSetInterval:
      return (c.arg >= kIntervalMinSeconds && c.arg <= kIntervalMaxSeconds)
                 ? kBleResultOk
                 : kBleResultUnsupported;
    default:
      return kBleResultUnsupported;
  }
}

void ble_encode_ack(const BleAck& a, uint8_t out[kBleAckLen]) {
  wr_le16(out + 0, a.cmd_id);
  out[2] = a.result;
}

// ---------------------------------------------------------------------------
// Conversiones LoRa -> BLE
// ---------------------------------------------------------------------------
bool ble_fix_from_lora(uint8_t lora_fix, uint8_t* ble_fix) {
  switch (lora_fix) {
    case 0: *ble_fix = kBleFixNone; return true;
    case 1: *ble_fix = kBleFix2d; return true;
    case 2: *ble_fix = kBleFix3d; return true;
    default: return false;  // el valor 3 no existe en LoRa
  }
}

uint8_t ble_battery_from_lora(uint8_t lora_battery) {
  return (lora_battery <= 100) ? lora_battery : kBleBatteryUnknown;
}

uint16_t ble_age_seconds(uint16_t fix_age_s, uint32_t elapsed_since_rx_s) {
  if (fix_age_s == kFixAgeNever) return kBleAgeMax;
  // Suma en 64 bits: nunca da la vuelta aunque elapsed sea enorme.
  const uint64_t total = static_cast<uint64_t>(fix_age_s) + elapsed_since_rx_s;
  return (total >= kBleAgeMax) ? kBleAgeMax : static_cast<uint16_t>(total);
}

bool ble_location_from_telemetry(const Telemetry& t, uint32_t ts, BleLocation* out) {
  if (out == nullptr) return false;
  memset(out, 0, sizeof(*out));
  out->hdop_x100 = kBleHdopUnknown;

  uint8_t fix = 0;
  if (!ble_fix_from_lora(t.fix(), &fix)) return false;
  out->fix = fix;

  if (fix == kBleFixNone) {
    // Sin fix: lat, lon y ts en 0. Se ignoran los valores que haya traido la trama.
    return true;
  }

  if (t.lat_e6 < -kMaxLat_e6 || t.lat_e6 > kMaxLat_e6 || t.lon_e6 < -kMaxLon_e6 ||
      t.lon_e6 > kMaxLon_e6) {
    memset(out, 0, sizeof(*out));
    out->hdop_x100 = kBleHdopUnknown;
    return false;
  }

  out->lat_e7 = e6_to_e7(t.lat_e6);
  out->lon_e7 = e6_to_e7(t.lon_e6);
  out->ts = ts;
  if (t.has_gps_quality) out->hdop_x100 = t.hdop_x100;
  return true;
}

}  // namespace ob
