#include "frame_codec.h"

#include <string.h>

#include "bytes.h"
#include "crc16.h"

namespace ob {

namespace {

// Offsets del encabezado comun
const size_t kOffType = 3;
const size_t kOffLen = 4;
const size_t kOffDevId = 5;
const size_t kHeaderLen = 7;
const size_t kCrcLen = 2;

// Offsets de la telemetria
const size_t kOffSeq = 7;
const size_t kOffFlags = 9;
const size_t kOffLat = 10;
const size_t kOffLon = 14;
const size_t kOffBat = 18;
const size_t kOffFixAge = 19;
const size_t kOffTlv = 21;

const size_t kTlvHeaderLen = 2;
const size_t kTlvFwLen = 3;
const size_t kTlvGpsLen = 3;

// Offsets de comando / ack
const size_t kOffCmdId = 7;
const size_t kOffCmdCode = 8;
const size_t kOffPlen = 9;
const size_t kOffParams = 10;
const size_t kOffResult = 9;

bool is_known_type(uint8_t t) { return t >= 0x01 && t <= 0x03; }

// Parte "paso 7" de la telemetria: largo minimo y recorrido de TLVs.
DecodeStatus parse_telemetry(const uint8_t* buf, size_t len, Telemetry* t) {
  if (len < kTelemetryBaseLen) return DecodeStatus::Malformed;

  t->seq = rd_be16(buf + kOffSeq);
  t->flags = buf[kOffFlags];
  t->lat_e6 = static_cast<int32_t>(rd_be32(buf + kOffLat));
  t->lon_e6 = static_cast<int32_t>(rd_be32(buf + kOffLon));
  t->battery_pct = buf[kOffBat];
  t->fix_age_s = rd_be16(buf + kOffFixAge);
  t->hdop_x100 = kHdopUnknown;

  const size_t end = len - kCrcLen;  // los TLV deben quedar estrictamente dentro
  size_t pos = kOffTlv;
  while (pos < end) {
    if (end - pos < kTlvHeaderLen) return DecodeStatus::Malformed;
    const uint8_t type = buf[pos];
    const size_t l = buf[pos + 1];
    if (l > end - pos - kTlvHeaderLen) return DecodeStatus::Malformed;
    const uint8_t* v = buf + pos + kTlvHeaderLen;

    if (type == kTlvFwVersion && l == kTlvFwLen) {
      t->has_fw_version = true;
      t->fw_major = v[0];
      t->fw_minor = v[1];
      t->fw_patch = v[2];
    } else if (type == kTlvGpsQuality && l == kTlvGpsLen) {
      t->has_gps_quality = true;
      t->sats = v[0];
      t->hdop_x100 = rd_be16(v + 1);
    }
    // Cualquier otro TLV (desconocido, o conocido con largo raro) se salta.
    pos += kTlvHeaderLen + l;
  }
  return DecodeStatus::Ok;
}

DecodeStatus parse_command(const uint8_t* buf, size_t len, Command* c) {
  if (len < kMinFrameLen) return DecodeStatus::Malformed;
  const size_t plen = buf[kOffPlen];
  if (len != kMinFrameLen + plen) return DecodeStatus::Malformed;
  c->cmd_id = buf[kOffCmdId];
  c->cmd_code = buf[kOffCmdCode];
  c->plen = static_cast<uint8_t>(plen);
  memcpy(c->params, buf + kOffParams, plen);
  return DecodeStatus::Ok;
}

DecodeStatus parse_ack(const uint8_t* buf, size_t len, Ack* a) {
  if (len != kMinFrameLen) return DecodeStatus::Malformed;
  a->cmd_id = buf[kOffCmdId];
  a->cmd_code = buf[kOffCmdCode];
  a->result = buf[kOffResult];
  return DecodeStatus::Ok;
}

// Escribe el encabezado (con LEN provisorio).
void put_header(uint8_t* out, FrameType type, uint16_t dev_id) {
  out[0] = kSync0;
  out[1] = kSync1;
  out[2] = kProtoVersion;
  out[kOffType] = static_cast<uint8_t>(type);
  out[kOffLen] = 0;
  wr_be16(out + kOffDevId, dev_id);
}

// Cierra la trama: fija LEN y agrega el CRC. `body_end` = bytes escritos hasta
// el final del cuerpo. El CRC cubre desde VER hasta el ultimo byte del cuerpo.
size_t seal(uint8_t* out, size_t body_end) {
  const size_t total = body_end + kCrcLen;
  out[kOffLen] = static_cast<uint8_t>(total);
  wr_be16(out + body_end, crc16_ccitt_false(out + 2, total - 4));
  return total;
}

}  // namespace

const char* to_string(DecodeStatus s) {
  switch (s) {
    case DecodeStatus::Ok: return "ok";
    case DecodeStatus::BadSync: return "sync";
    case DecodeStatus::BadVersion: return "version";
    case DecodeStatus::BadLength: return "length";
    case DecodeStatus::BadCrc: return "crc";
    case DecodeStatus::UnknownType: return "type";
    case DecodeStatus::WrongDevId: return "devid";
    case DecodeStatus::Malformed: return "malformed";
  }
  return "?";
}

DecodeStatus decode_frame(const uint8_t* buf, size_t n, uint16_t expected_dev_id, Frame* out) {
  if (buf == nullptr || out == nullptr) return DecodeStatus::Malformed;
  memset(out, 0, sizeof(*out));

  // 1. SYNC
  if (n < 2 || buf[0] != kSync0 || buf[1] != kSync1) return DecodeStatus::BadSync;
  // 2. VER
  if (n < 3 || buf[2] != kProtoVersion) return DecodeStatus::BadVersion;
  // 3. LEN == bytes recibidos y dentro del rango permitido
  if (n < 5) return DecodeStatus::BadLength;
  const size_t len = buf[kOffLen];
  if (len != n || len < kMinFrameLen || len > kMaxFrameLen) return DecodeStatus::BadLength;
  // 4. CRC sobre [2 .. LEN-3]
  const uint16_t crc_rx = rd_be16(buf + len - kCrcLen);
  if (crc_rx != crc16_ccitt_false(buf + 2, len - 4)) return DecodeStatus::BadCrc;
  // 5. TYPE conocido
  const uint8_t type = buf[kOffType];
  if (!is_known_type(type)) return DecodeStatus::UnknownType;
  // 6. DEV_ID
  const uint16_t dev_id = rd_be16(buf + kOffDevId);
  if (dev_id != expected_dev_id) return DecodeStatus::WrongDevId;

  out->type = static_cast<FrameType>(type);
  out->dev_id = dev_id;

  // 7. Largo minimo para el TYPE, TLV y PLEN dentro de la trama
  switch (out->type) {
    case FrameType::Telemetry: return parse_telemetry(buf, len, &out->telemetry);
    case FrameType::Command: return parse_command(buf, len, &out->command);
    case FrameType::Ack: return parse_ack(buf, len, &out->ack);
  }
  return DecodeStatus::UnknownType;
}

bool telemetry_is_plausible(const Telemetry& t) {
  const uint8_t fix = t.fix();
  if (fix > 2) return false;  // FIX = 3 no existe en LoRa
  if (t.reserved_bits_set()) return false;               // bits 5-7 deben ser 0
  if (t.reboot() && !t.has_fw_version) return false;     // FW_VERSION obligatorio con REINICIO
  if (t.battery_pct > 100 && t.battery_pct != kBatteryUnknown) return false;
  if (fix == 0) return t.lat_e6 == 0 && t.lon_e6 == 0;  // sin fix: la especificacion pide 0
  return t.lat_e6 >= -kMaxLatE6 && t.lat_e6 <= kMaxLatE6 && t.lon_e6 >= -kMaxLonE6 &&
         t.lon_e6 <= kMaxLonE6;
}

size_t encode_telemetry(uint16_t dev_id, const Telemetry& t, uint8_t* out, size_t cap) {
  const size_t need = kTelemetryBaseLen + (t.has_fw_version ? kTlvHeaderLen + kTlvFwLen : 0) +
                      (t.has_gps_quality ? kTlvHeaderLen + kTlvGpsLen : 0);
  if (out == nullptr || need > kMaxFrameLen || need > cap) return 0;
  // Al enviar no se produce nada que el receptor deba descartar (misma regla que al recibir).
  if (!telemetry_is_plausible(t)) return 0;

  put_header(out, FrameType::Telemetry, dev_id);
  wr_be16(out + kOffSeq, t.seq);
  out[kOffFlags] = t.flags;
  wr_be32(out + kOffLat, static_cast<uint32_t>(t.lat_e6));
  wr_be32(out + kOffLon, static_cast<uint32_t>(t.lon_e6));
  out[kOffBat] = t.battery_pct;
  wr_be16(out + kOffFixAge, t.fix_age_s);

  size_t pos = kOffTlv;
  if (t.has_fw_version) {
    out[pos++] = kTlvFwVersion;
    out[pos++] = static_cast<uint8_t>(kTlvFwLen);
    out[pos++] = t.fw_major;
    out[pos++] = t.fw_minor;
    out[pos++] = t.fw_patch;
  }
  if (t.has_gps_quality) {
    out[pos++] = kTlvGpsQuality;
    out[pos++] = static_cast<uint8_t>(kTlvGpsLen);
    out[pos++] = t.sats;
    wr_be16(out + pos, t.hdop_x100);
    pos += 2;
  }
  return seal(out, pos);
}

size_t encode_command(uint16_t dev_id, const Command& c, uint8_t* out, size_t cap) {
  if (out == nullptr || c.plen > kMaxCmdParams) return 0;
  const size_t need = kMinFrameLen + c.plen;
  if (need > cap) return 0;

  put_header(out, FrameType::Command, dev_id);
  out[kOffCmdId] = c.cmd_id;
  out[kOffCmdCode] = c.cmd_code;
  out[kOffPlen] = c.plen;
  memcpy(out + kOffParams, c.params, c.plen);
  return seal(out, kOffParams + c.plen);
}

size_t encode_ack(uint16_t dev_id, const Ack& a, uint8_t* out, size_t cap) {
  if (out == nullptr || kMinFrameLen > cap) return 0;
  if (a.result > kAckFailed) return 0;  // solo existen OK, UNSUPPORTED, INVALID_PARAM, FAILED

  put_header(out, FrameType::Ack, dev_id);
  out[kOffCmdId] = a.cmd_id;
  out[kOffCmdCode] = a.cmd_code;
  out[kOffResult] = a.result;
  return seal(out, kOffResult + 1);
}

}  // namespace ob
