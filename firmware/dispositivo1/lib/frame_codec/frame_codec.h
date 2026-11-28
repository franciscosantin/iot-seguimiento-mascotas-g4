// Codec de la trama LoRa collar <-> unidad (Interfaz 1 de la especificacion comun).
// Misma logica que firmware/dispositivo2/lib/frame_codec: las dos puntas codifican igual.
// Trama big-endian: SYNC(2) | VER(1) | TYPE(1) | LEN(1) | DEV_ID(2) | BODY | CRC(2)
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ob {

// ---- Constantes del protocolo ----
constexpr uint8_t kSync0 = 0xAA;
constexpr uint8_t kSync1 = 0x55;
constexpr uint8_t kProtoVersion = 0x01;
constexpr size_t kMinFrameLen = 12;
constexpr size_t kMaxFrameLen = 64;
constexpr size_t kTelemetryBaseLen = 23;
constexpr size_t kMaxCmdParams = kMaxFrameLen - kMinFrameLen;

enum class FrameType : uint8_t {
  Telemetry = 0x01,
  Command = 0x02,
  Ack = 0x03,
};

// ---- FLAGS de la telemetria ----
constexpr uint8_t kFlagFixMask = 0x03;
constexpr uint8_t kFlagContinuousListen = 1 << 2;
constexpr uint8_t kFlagPowerSave = 1 << 3;
constexpr uint8_t kFlagReboot = 1 << 4;
constexpr uint8_t kFlagReservedMask = 0xE0;

// ---- Comandos, resultados de ACK y TLV ----
constexpr uint8_t kCmdSetInterval = 0x01;
constexpr uint8_t kCmdFindMe = 0x02;
constexpr uint8_t kCmdRequestTelemetry = 0x03;

constexpr uint8_t kAckOk = 0x00;
constexpr uint8_t kAckUnsupported = 0x01;
constexpr uint8_t kAckInvalidParam = 0x02;
constexpr uint8_t kAckFailed = 0x03;

constexpr uint8_t kTlvFwVersion = 0x01;
constexpr uint8_t kTlvGpsQuality = 0x20;

// ---- Rangos y valores "desconocido" ----
constexpr int32_t kMaxLatE6 = 90000000;
constexpr int32_t kMaxLonE6 = 180000000;
constexpr uint8_t kBatteryUnknown = 0xFF;
constexpr uint16_t kFixAgeNever = 0xFFFF;
constexpr uint16_t kHdopUnknown = 0xFFFF;

// ---- Cuerpos decodificados ----
struct Telemetry {
  uint16_t seq;
  uint8_t flags;
  int32_t lat_e6;
  int32_t lon_e6;
  uint8_t battery_pct;
  uint16_t fix_age_s;

  bool has_fw_version;
  uint8_t fw_major, fw_minor, fw_patch;

  bool has_gps_quality;
  uint8_t sats;
  uint16_t hdop_x100;

  uint8_t fix() const { return static_cast<uint8_t>(flags & kFlagFixMask); }
  bool continuous_listen() const { return (flags & kFlagContinuousListen) != 0; }
  bool power_save() const { return (flags & kFlagPowerSave) != 0; }
  bool reboot() const { return (flags & kFlagReboot) != 0; }
  bool reserved_bits_set() const { return (flags & kFlagReservedMask) != 0; }
};

struct Command {
  uint8_t cmd_id;
  uint8_t cmd_code;
  uint8_t plen;
  uint8_t params[kMaxCmdParams];
};

struct Ack {
  uint8_t cmd_id;
  uint8_t cmd_code;
  uint8_t result;
};

struct Frame {
  FrameType type;
  uint16_t dev_id;
  Telemetry telemetry;
  Command command;
  Ack ack;
};

// ---- Decodificacion ----
// Cada valor es el paso de validacion de la especificacion que fallo, en orden.
enum class DecodeStatus : uint8_t {
  Ok = 0,
  BadSync,
  BadVersion,
  BadLength,
  BadCrc,
  UnknownType,
  WrongDevId,
  Malformed,
};

const char* to_string(DecodeStatus s);

// Valida una trama completa en el orden de la especificacion. `out` solo vale si devuelve Ok.
DecodeStatus decode_frame(const uint8_t* buf, size_t n, uint16_t expected_dev_id, Frame* out);

// Datos posibles y coherentes: FIX 0..2, bits reservados en 0, REINICIO con FW_VERSION,
// bateria 0..100 o 0xFF, sin fix LAT/LON en 0 y con fix coordenadas en rango.
bool telemetry_is_plausible(const Telemetry& t);

// ---- Codificacion ----
// Devuelven el largo escrito, o 0 si no entra en `cap` o los datos no son validos.
size_t encode_telemetry(uint16_t dev_id, const Telemetry& t, uint8_t* out, size_t cap);
size_t encode_command(uint16_t dev_id, const Command& c, uint8_t* out, size_t cap);
size_t encode_ack(uint16_t dev_id, const Ack& a, uint8_t* out, size_t cap);

}  // namespace ob
