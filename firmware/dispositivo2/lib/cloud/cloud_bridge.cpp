#include "cloud_bridge.h"

#include <stdio.h>
#include <string.h>

#include "ble_profile.h"

namespace ob {

namespace {

constexpr uint32_t kIngestMinMs = 1100;     // la plataforma admite 1 reporte/s por dispositivo
constexpr uint32_t kPollMs = 3000;          // cada cuanto se pregunta por comandos
constexpr uint32_t kBackoffBaseMs = 2000;
constexpr uint32_t kBackoffMaxMs = 60000;
constexpr uint32_t kNoTimeFallbackMs = 20000;  // sin hora tras 20 s: se sigue con seq propio
constexpr uint32_t kUnitAckTimeoutMs = 15000;  // la unidad contesta en ~4 s; esto es solo una red de seguridad
constexpr uint8_t kAckMaxAttempts = 3;
constexpr uint16_t kBleIdBase = 0x8000;  // lejos de los ids que se escriben a mano en la consola

bool due(uint32_t now, uint32_t at) { return static_cast<int32_t>(now - at) >= 0; }
bool is_2xx(int s) { return s >= 200 && s < 300; }
bool is_auth(int s) { return s == 401 || s == 403; }

}  // namespace

CloudBridge::CloudBridge(IHttp* http, BleSim* ble, IConsoleOut* out, uint32_t seq_fallback)
    : http_(http),
      ble_(ble),
      out_(out),
      seq_fallback_(seq_fallback),
      enabled_(false),
      fresh_(false),
      drain_(false),
      enabled_at_(0),
      unix_s_(0),
      req_(Req::None),
      next_ingest_(0),
      next_poll_(0),
      backoff_until_(0),
      fail_streak_(0),
      ever_sent_(false),
      sent_loc_(0),
      sent_st_(0),
      build_loc_(0),
      build_st_(0),
      last_seq_(0),
      last_seq_sent_(0),
      cmd_(Cmd::None),
      ble_id_(0),
      next_ble_id_(kBleIdBase),
      cmd_started_(0),
      ack_ok_(false),
      ack_detail_(nullptr),
      ack_attempts_(0) {
  memset(&stats_, 0, sizeof(stats_));
  memset(cmd_id_, 0, sizeof(cmd_id_));
  body_[0] = '\0';
  resp_[0] = '\0';
}

void CloudBridge::enable(bool on) {
  if (on == enabled_) return;
  enabled_ = on;
  if (on) {
    fresh_ = true;
    fail_streak_ = 0;
    ever_sent_ = false;
    cmd_ = Cmd::None;
    ble_->set_connected(true);  // "el celular se conecta": la unidad publica lo ultimo que sabe
  } else {
    if (req_ != Req::None) drain_ = true;
    req_ = Req::None;
    cmd_ = Cmd::None;
    ble_->set_connected(false);
  }
}

bool CloudBridge::time_ok(uint32_t now) const {
  return unix_s_ != 0 || static_cast<uint32_t>(now - enabled_at_) >= kNoTimeFallbackMs;
}

bool CloudBridge::dirty() const {
  if (!ever_sent_) return ble_->has_location() || ble_->has_status();
  return ble_->location_notifies() != sent_loc_ || ble_->status_notifies() != sent_st_;
}

void CloudBridge::fail(uint32_t now) {
  ++stats_.http_failures;
  if (fail_streak_ < 255) ++fail_streak_;
  uint32_t wait = kBackoffBaseMs;
  for (uint8_t i = 1; i < fail_streak_ && wait < kBackoffMaxMs; ++i) wait *= 2;
  if (wait > kBackoffMaxMs) wait = kBackoffMaxMs;
  backoff_until_ = now + wait;
  char t[72];
  snprintf(t, sizeof(t), "nube: sin respuesta util (falla %u), reintento en %lu s",
           static_cast<unsigned>(fail_streak_), static_cast<unsigned long>(wait / 1000));
  say(t);
}

void CloudBridge::auth_rejected(int status) {
  char t[96];
  snprintf(t, sizeof(t), "nube: token RECHAZADO (HTTP %d). Puente apagado; cargalo de nuevo con 'cloud token'.",
           status);
  say(t);
  enable(false);
}

void CloudBridge::check_unit_ack(uint32_t now) {
  if (cmd_ != Cmd::WaitingUnit) return;
  uint8_t raw[kBleAckLen];
  if (ble_->peek_ack(raw)) {
    const uint16_t id = static_cast<uint16_t>(raw[0] | (raw[1] << 8));
    if (id == ble_id_) {  // es el nuestro: lo retiramos (los de la consola quedan para la consola)
      ble_->take_ack(raw);
      const uint8_t result = raw[2];
      ack_ok_ = (result == kBleResultOk);
      ack_detail_ = result == kBleResultBusy          ? "unidad ocupada"
                    : result == kBleResultUnsupported ? "comando o parametro no soportado"
                    : result == kBleResultNoResponse  ? "sin respuesta del collar"
                                                      : "error";
      ack_attempts_ = 0;
      cmd_ = Cmd::AckReady;
      char t[80];
      snprintf(t, sizeof(t), "nube: la unidad contesto id=%u resultado=%u", static_cast<unsigned>(id),
               static_cast<unsigned>(result));
      say(t);
      return;
    }
  }
  if (static_cast<uint32_t>(now - cmd_started_) > kUnitAckTimeoutMs) {
    ack_ok_ = false;
    ack_detail_ = "la unidad no contesto";
    ack_attempts_ = 0;
    cmd_ = Cmd::AckReady;
  }
}

bool CloudBridge::start_ingest(uint32_t now) {
  const bool use_unix = unix_s_ != 0;
  uint32_t seq;
  if (use_unix) {
    seq = unix_s_ > last_seq_ ? unix_s_ : last_seq_ + 1;  // creciente aunque se reinicie la placa
  } else {
    seq = last_seq_ == 0 ? seq_fallback_ : last_seq_ + 1;
  }

  BleLocation loc;
  BleStatus st;
  const bool has_loc = ble_->has_location() && ble_decode_location(ble_->location_value(), kBleLocationLen, &loc);
  const bool has_st = ble_->has_status() && ble_decode_status(ble_->status_value(), kBleStatusLen, &st);
  char fw[kBleFwVersionMax + 1];
  size_t fw_n = ble_format_fw_version(UNIT_FW_MAJOR, UNIT_FW_MINOR, UNIT_FW_PATCH, fw, kBleFwVersionMax);
  fw[fw_n] = '\0';

  const size_t n = cloud_build_report(has_loc ? &loc : nullptr, has_st ? &st : nullptr, fw, seq,
                                      use_unix ? unix_s_ : 0, body_, sizeof(body_));
  if (n == 0) return false;
  if (!http_->start(HttpMethod::Post, "/v1/ingest", body_)) return false;

  last_seq_sent_ = seq;
  build_loc_ = ble_->location_notifies();
  build_st_ = ble_->status_notifies();
  req_ = Req::Ingest;
  next_ingest_ = now + kIngestMinMs;
  return true;
}

void CloudBridge::start_poll(uint32_t now) {
  if (!http_->start(HttpMethod::Get, "/v1/bridge/commands?wait=0", nullptr)) return;
  req_ = Req::Poll;
  next_poll_ = now + kPollMs;
}

void CloudBridge::start_ack(uint32_t now) {
  (void)now;
  char path[96];
  snprintf(path, sizeof(path), "/v1/bridge/commands/%s/ack", cmd_id_);  // cmd_id_ ya fue validado
  const size_t n = cloud_build_ack(ack_ok_, ack_detail_, body_, sizeof(body_));
  if (n == 0) return;
  if (!http_->start(HttpMethod::Post, path, body_)) return;
  req_ = Req::Ack;
}

void CloudBridge::issue_command(uint32_t now, const CloudCommand& c) {
  ++stats_.cmds_received;
  strncpy(cmd_id_, c.id, sizeof(cmd_id_) - 1);
  cmd_id_[sizeof(cmd_id_) - 1] = '\0';
  ack_attempts_ = 0;

  if (c.opcode == 0) {  // llego un comando que no entendemos: se contesta error, no se ignora
    ack_ok_ = false;
    ack_detail_ = "comando no soportado";
    cmd_ = Cmd::AckReady;
    say("nube: comando desconocido, se responde error");
    return;
  }
  ble_id_ = next_ble_id_;
  next_ble_id_ = static_cast<uint16_t>(next_ble_id_ == 0xFFFF ? kBleIdBase : next_ble_id_ + 1);
  uint8_t w[kBleCommandLen] = {static_cast<uint8_t>(ble_id_ & 0xFF), static_cast<uint8_t>(ble_id_ >> 8), c.opcode,
                               static_cast<uint8_t>(c.arg & 0xFF), static_cast<uint8_t>(c.arg >> 8)};
  char t[128];
  if (ble_->write_command(w, sizeof(w))) {
    cmd_ = Cmd::WaitingUnit;
    cmd_started_ = now;
    snprintf(t, sizeof(t), "nube: comando %s -> unidad (opcode=%u arg=%u id=%u)", cmd_id_,
             static_cast<unsigned>(c.opcode), static_cast<unsigned>(c.arg), static_cast<unsigned>(ble_id_));
  } else {
    ack_ok_ = false;
    ack_detail_ = "unidad no disponible";
    cmd_ = Cmd::AckReady;
    snprintf(t, sizeof(t), "nube: comando %s NO entro en la unidad (cola llena o sin conexion)", cmd_id_);
  }
  say(t);
}

void CloudBridge::on_response(uint32_t now, int status) {
  const Req what = req_;
  req_ = Req::None;
  char t[128];

  if (is_auth(status)) {
    auth_rejected(status);
    return;
  }

  if (what == Req::Ingest) {
    if (is_2xx(status)) {
      ever_sent_ = true;
      sent_loc_ = build_loc_;
      sent_st_ = build_st_;
      last_seq_ = last_seq_sent_;
      fail_streak_ = 0;
      ++stats_.reports_ok;
      snprintf(t, sizeof(t), "nube: reporte seq=%lu enviado (HTTP %d)", static_cast<unsigned long>(last_seq_), status);
      say(t);
    } else if (status == 0 || status == 429 || status >= 500) {
      fail(now);  // sigue "sucio": se reenvia lo ULTIMO que se sepa
    } else {
      ever_sent_ = true;  // 4xx: el dato es el problema; reenviarlo igual seria un bucle
      sent_loc_ = build_loc_;
      sent_st_ = build_st_;
      last_seq_ = last_seq_sent_;
      ++stats_.reports_rejected;
      snprintf(t, sizeof(t), "nube: reporte RECHAZADO (HTTP %d), se descarta", status);
      say(t);
    }
    return;
  }

  if (what == Req::Poll) {
    if (!is_2xx(status)) {
      fail(now);
      return;
    }
    fail_streak_ = 0;
    CloudCommand c;
    const CloudParse p = cloud_parse_command(resp_, &c);
    if (p == CloudParse::Command || p == CloudParse::Unsupported) {
      issue_command(now, c);
    } else if (p == CloudParse::Malformed) {
      ++stats_.cmds_malformed;
      if (stats_.cmds_malformed % 10 == 1) say("nube: comando con formato invalido, se ignora");
    }
    return;
  }

  if (what == Req::Ack) {
    const bool gone = status == 404 || status == 409 || status == 410;  // ya no existe / ya confirmado
    if (is_2xx(status) || gone) {
      ++stats_.cmds_acked;
      fail_streak_ = 0;
      snprintf(t, sizeof(t), "nube: comando %s confirmado (%s, HTTP %d)", cmd_id_, ack_ok_ ? "ok" : "error", status);
      say(t);
      cmd_ = Cmd::None;
    } else {
      fail(now);
      if (++ack_attempts_ >= kAckMaxAttempts) {
        say("nube: no se pudo confirmar el comando tras 3 intentos, se abandona");
        cmd_ = Cmd::None;
      }
    }
  }
}

void CloudBridge::tick(uint32_t now) {
  if (!enabled_) {
    if (drain_) {  // retiramos el pedido que quedo en vuelo al apagar
      int s;
      if (http_->poll(&s, resp_, sizeof(resp_))) drain_ = false;
    }
    return;
  }
  if (fresh_) {
    fresh_ = false;
    enabled_at_ = next_ingest_ = next_poll_ = backoff_until_ = now;
  }
  check_unit_ack(now);

  if (req_ != Req::None) {
    int status = 0;
    if (http_->poll(&status, resp_, sizeof(resp_))) on_response(now, status);
    return;
  }
  if (drain_) {
    int s;
    if (http_->poll(&s, resp_, sizeof(resp_))) drain_ = false;
    return;
  }
  if (!due(now, backoff_until_)) return;

  if (cmd_ == Cmd::AckReady) {
    start_ack(now);
    return;
  }
  if (dirty() && time_ok(now) && due(now, next_ingest_)) {
    if (start_ingest(now)) return;
  }
  if (cmd_ == Cmd::None && due(now, next_poll_)) start_poll(now);
}

size_t CloudBridge::describe(char* buf, size_t cap) const {
  if (buf == nullptr || cap == 0) return 0;
  const int n = snprintf(buf, cap, "nube: %s reportes_ok=%lu rechazados=%lu fallas=%lu comandos=%lu/%lu hora=%s",
                         enabled_ ? "ACTIVA" : "apagada", static_cast<unsigned long>(stats_.reports_ok),
                         static_cast<unsigned long>(stats_.reports_rejected),
                         static_cast<unsigned long>(stats_.http_failures),
                         static_cast<unsigned long>(stats_.cmds_acked), static_cast<unsigned long>(stats_.cmds_received),
                         unix_s_ != 0 ? "ok" : "sin_hora");
  if (n < 0) {
    buf[0] = '\0';
    return 0;
  }
  return static_cast<size_t>(n) >= cap ? cap - 1 : static_cast<size_t>(n);
}

}  // namespace ob
