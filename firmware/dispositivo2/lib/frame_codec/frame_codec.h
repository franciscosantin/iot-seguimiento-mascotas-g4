// Codec de la trama LoRa collar <-> unidad (Interfaz 1, especificacion v1).
//
// Logica pura: no incluye Arduino.h, no aloca memoria dinamica y todo es de
// tamano fijo. Se prueba en la PC contra los vectores oficiales.
//
// Estructura de toda trama (big-endian):
//   SYNC(2)=AA 55 | VER(1)=01 | TYPE(1) | LEN(1) | DEV_ID(2) | BODY... | CRC(2)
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
constexpr size_t kTelemetryBaseLen = 23;                    // sin TLVs
constexpr size_t kMaxCmdParams = kMaxFrameLen - kMinFrameLen;  // 52

enum class FrameType : uint8_t {
  Telemetry = 0x01,  // collar -> unidad
  Command = 0x02,    // unidad -> collar
  Ack = 0x03,        // collar -> unidad
};

// Bits de FLAGS (telemetria)
constexpr uint8_t kFlagFixMask = 0x03;           // bits 0-1: 0=none 1=2D 2=3D
constexpr uint8_t kFlagContinuousListen = 1 << 2;  // 1 = el collar escucha siempre
constexpr uint8_t kFlagPowerSave = 1 << 3;
constexpr uint8_t kFlagReboot = 1 << 4;          // 1 en las primeras 3 tramas tras reset
constexpr uint8_t kFlagReservedMask = 0xE0;      // bits 5-7: reservados, hoy deben ser 0

// Codigos de comando (CMD_CODE)
constexpr uint8_t kCmdSetInterval = 0x01;       // PLEN=2, u16 segundos (5..3600)
constexpr uint8_t kCmdFindMe = 0x02;            // PLEN=1, u8 segundos (0..60)
constexpr uint8_t kCmdRequestTelemetry = 0x03;  // PLEN=0

// Resultados de ACK (RESULT)
constexpr uint8_t kAckOk = 0x00;
constexpr uint8_t kAckUnsupported = 0x01;
constexpr uint8_t kAckInvalidParam = 0x02;
constexpr uint8_t kAckFailed = 0x03;

// Tipos de TLV conocidos
constexpr uint8_t kTlvFwVersion = 0x01;   // L=3: major, minor, patch
constexpr uint8_t kTlvGpsQuality = 0x20;  // L=3: sats(u8), hdop_x100(u16)

// Rangos validos de coordenadas, en grados x 10^6
constexpr int32_t kMaxLatE6 = 90000000;
constexpr int32_t kMaxLonE6 = 180000000;

// Valores "desconocido"
constexpr uint8_t kBatteryUnknown = 0xFF;
constexpr uint16_t kFixAgeNever = 0xFFFF;
constexpr uint16_t kHdopUnknown = 0xFFFF;

// ---- Cuerpos decodificados ----
struct Telemetry {
  uint16_t seq;
  uint8_t flags;
  int32_t lat_e6;  // grados x 10^6 (0 si no hay fix)
  int32_t lon_e6;
  uint8_t battery_pct;  // 0..100, kBatteryUnknown si no se sabe
  uint16_t fix_age_s;   // kFixAgeNever si nunca hubo fix

  bool has_fw_version;  // TLV 0x01 presente
  uint8_t fw_major, fw_minor, fw_patch;

  bool has_gps_quality;  // TLV 0x20 presente
  uint8_t sats;
  uint16_t hdop_x100;  // kHdopUnknown si no se sabe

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
  uint8_t params[kMaxCmdParams];  // big-endian
};

struct Ack {
  uint8_t cmd_id;
  uint8_t cmd_code;
  uint8_t result;
};

struct Frame {
  FrameType type;
  uint16_t dev_id;
  Telemetry telemetry;  // valido si type == Telemetry
  Command command;      // valido si type == Command
  Ack ack;              // valido si type == Ack
};

// ---- Decodificacion y validacion ----
// Cada valor corresponde al paso de la especificacion que fallo (en orden).
enum class DecodeStatus : uint8_t {
  Ok = 0,
  BadSync,      // paso 1
  BadVersion,   // paso 2
  BadLength,    // paso 3
  BadCrc,       // paso 4
  UnknownType,  // paso 5
  WrongDevId,   // paso 6
  Malformed,    // paso 7: largo minimo / TLV / PLEN inconsistentes
};

const char* to_string(DecodeStatus s);

// Valida `buf[0..n)` (una trama completa) en el orden estricto de la
// especificacion y devuelve al primer fallo. `out` solo es valido si Ok.
// Politica de TLV (la especificacion solo dice "si se desconoce T, se saltan
// L bytes"; el resto es decision de diseno, documentada en el README):
//   - desconocido: se salta.
//   - conocido con largo distinto al esperado: se ignora (no rompe extensiones).
//   - conocido repetido: gana el ULTIMO.
// decode_frame() solo valida la FORMA de la trama; el contrato semantico
// (bits reservados, REINICIO con FW_VERSION, datos posibles) lo comprueba
// telemetry_is_plausible() (ver abajo).
DecodeStatus decode_frame(const uint8_t* buf, size_t n, uint16_t expected_dev_id, Frame* out);

// ---- Validacion semantica ----
// decode_frame() garantiza que la trama esta BIEN FORMADA; esto comprueba que
// los DATOS no se contradigan ni sean imposibles. Falla si:
//   - FIX > 2 (el valor 3 no existe en LoRa);
//   - BAT no esta en 0..100 ni es 0xFF (desconocida);
//   - FIX = 0 y LAT/LON no son cero (la especificacion los define en 0);
//   - FIX = 1 o 2 y LAT/LON salen de rango (|lat| <= 90, |lon| <= 180);
//   - algun bit reservado de FLAGS (5-7) esta en 1 (la especificacion exige 0);
//   - REINICIO = 1 sin el TLV FW_VERSION (la especificacion lo exige).
// Un emisor que incumple el contrato puede haber interpretado mal el resto de
// la trama: se descarta entera (decision del grupo: rechazo estricto).
bool telemetry_is_plausible(const Telemetry& t);

// ---- Codificacion ----
// Devuelven el largo escrito, o 0 si no entra en `cap` o los datos no son validos.
// Al ENVIAR se es estricto: encode_telemetry rechaza datos no plausibles,
// bits reservados en 1 y REINICIO sin FW_VERSION; encode_ack rechaza un RESULT
// fuera de los cuatro definidos (0..3).
size_t encode_telemetry(uint16_t dev_id, const Telemetry& t, uint8_t* out, size_t cap);
size_t encode_command(uint16_t dev_id, const Command& c, uint8_t* out, size_t cap);
size_t encode_ack(uint16_t dev_id, const Ack& a, uint8_t* out, size_t cap);

}  // namespace ob
