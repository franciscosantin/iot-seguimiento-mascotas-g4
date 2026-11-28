// Codec del Perfil BLE v1 de Ovenbird (Interfaz 1b: unidad <-> app).
//
// Logica pura: solo arma y lee los BYTES de las caracteristicas. No usa
// Bluetooth ni Arduino. Todo multibyte va en LITTLE-endian (la trama LoRa va
// en big-endian: de ahi la necesidad de convertir).
//
//   LOCATION    (16 B, read+notify)  posicion
//   STATUS      ( 8 B, read+notify)  estado del collar
//   COMMAND     ( 5 B, write)        lo escribe la app
//   COMMAND_ACK ( 3 B, notify)       respuesta de la unidad
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "frame_codec.h"  // Telemetry (lado LoRa)

namespace ob {

// ---- Tamanos fijos de las caracteristicas ----
constexpr size_t kBleLocationLen = 16;
constexpr size_t kBleStatusLen = 8;
constexpr size_t kBleCommandLen = 5;
constexpr size_t kBleAckLen = 3;

// ---- Opcodes BLE (OJO: distintos de los CMD_CODE de LoRa) ----
constexpr uint8_t kBleOpFindMe = 1;       // LoRa 0x02
constexpr uint8_t kBleOpSetInterval = 2;  // LoRa 0x01

// ---- COMMAND_ACK.result ----
constexpr uint8_t kBleResultOk = 0;
constexpr uint8_t kBleResultBusy = 1;
constexpr uint8_t kBleResultUnsupported = 2;
constexpr uint8_t kBleResultNoResponse = 3;

// ---- Rangos validos de los argumentos (en segundos) ----
constexpr uint16_t kFindMeMaxSeconds = 60;  // 0 = detener
constexpr uint16_t kIntervalMinSeconds = 5;
constexpr uint16_t kIntervalMaxSeconds = 3600;

// ---- Valores especiales ----
constexpr uint8_t kBleFixNone = 0;
constexpr uint8_t kBleFix2d = 2;
constexpr uint8_t kBleFix3d = 3;
constexpr uint16_t kBleHdopUnknown = 0xFFFF;
constexpr uint8_t kBleBatteryUnknown = 255;
constexpr uint16_t kBleAgeMax = 65535;
constexpr uint8_t kBleFlagCollarOnline = 0x01;  // STATUS.flags bit 0

// ---- Estructuras (datos ya "entendidos") ----
struct BleLocation {
  int32_t lat_e7;  // grados x 10^7 (0 si no hay fix)
  int32_t lon_e7;
  uint16_t hdop_x100;  // kBleHdopUnknown si no se sabe
  uint8_t fix;         // 0 sin fix, 2 = 2D, 3 = 3D
  uint32_t ts;         // segundos Unix UTC, 0 = desconocido
};

struct BleStatus {
  uint8_t battery_pct;  // 0..100, 255 = desconocido
  int8_t rssi_dbm;
  int8_t snr_db;
  bool collar_online;
  uint16_t seq;    // contador PROPIO de la unidad (no el SEQ del collar)
  uint16_t age_s;  // antiguedad de la posicion, saturado en 65535
};

struct BleCommand {
  uint16_t cmd_id;
  uint8_t opcode;
  uint16_t arg;  // segundos
};

struct BleAck {
  uint16_t cmd_id;
  uint8_t result;
};

// ---- Codificacion (unidad -> app). `out` debe tener el tamano fijo indicado ----
void ble_encode_location(const BleLocation& l, uint8_t out[kBleLocationLen]);
void ble_encode_status(const BleStatus& s, uint8_t out[kBleStatusLen]);
void ble_encode_ack(const BleAck& a, uint8_t out[kBleAckLen]);

// ---- Decodificacion ----
// Devuelven false si `len` no es exactamente el tamano de la caracteristica.
bool ble_decode_location(const uint8_t* data, size_t len, BleLocation* out);
bool ble_decode_status(const uint8_t* data, size_t len, BleStatus* out);
// COMMAND llega de la app: es una ENTRADA NO CONFIABLE.
bool ble_decode_command(const uint8_t* data, size_t len, BleCommand* out);

// Valida opcode y rango. Devuelve kBleResultOk o kBleResultUnsupported (2).
//   find_me: arg 0..60   set_interval: arg 5..3600   otro opcode: no soportado
uint8_t ble_validate_command(const BleCommand& c);

// ---- Conversiones LoRa -> BLE ----
// RESULT del ACK del collar -> COMMAND_ACK.result de BLE:
//   0x00 OK -> 0 (ok); 0x01 UNSUPPORTED / 0x02 INVALID_PARAM / 0x03 FAILED / otro -> 2.
// (Las otras respuestas de BLE, 1 ocupado y 3 sin respuesta, las decide la unidad.)
uint8_t ble_result_from_lora_ack(uint8_t lora_result);

// FIX LoRa 0/1/2 -> BLE 0/2/3. Devuelve false si el valor LoRa no existe.
bool ble_fix_from_lora(uint8_t lora_fix, uint8_t* ble_fix);

// Bateria: 0..100 pasa igual; 0xFF o cualquier valor > 100 -> 255 (desconocido).
uint8_t ble_battery_from_lora(uint8_t lora_battery);

// age_s = min(65535, FIX_AGE + segundos desde la recepcion). Si el collar
// nunca tuvo fix (FIX_AGE = 0xFFFF) -> 65535.
uint16_t ble_age_seconds(uint16_t fix_age_s, uint32_t elapsed_since_rx_s);

// Arma LOCATION desde una telemetria LoRa (big-endian, x10^6 -> x10^7).
//  - sin fix: lat/lon/ts van en 0 (la app no dibuja la posicion);
//  - hdop: del TLV GPS_QUALITY si vino, si no 0xFFFF.
// Devuelve false (y no hay posicion valida) si los datos son absurdos:
// FIX = 3, BAT imposible, sin fix con coordenadas distintas de cero, latitud
// fuera de +-90 o longitud fuera de +-180 (ver telemetry_is_plausible).
// `ts` lo aporta quien llama (0 si la unidad no conoce la hora).
bool ble_location_from_telemetry(const Telemetry& t, uint32_t ts, BleLocation* out);

}  // namespace ob
