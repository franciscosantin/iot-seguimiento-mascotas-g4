#include "unit.h"

#include <string.h>

#include "bytes.h"

namespace ob {

Unit::Unit(uint16_t dev_id, IRadio* radio, IBle* ble, uint8_t first_lora_cmd_id)
    : dev_id_(dev_id),
      radio_(radio),
      ble_(ble),
      link_(),
      bridge_(dev_id, this, first_lora_cmd_id),
      stream_(),
      started_(false),
      ble_connected_(false),
      status_seq_(0),
      last_status_ms_(0),
      fw_requests_(0),
      last_fw_request_ms_(0),
      fw_request_pending_(false),
      fw_request_id_(0) {
  memset(&stats_, 0, sizeof(stats_));
  stats_.last_reject = DecodeStatus::Ok;

  // Valor inicial de LOCATION: "sin posicion" (fix 0, lat/lon/ts en 0). Un READ
  // antes de que llegue el primer dato devuelve algo valido, no basura.
  BleLocation none;
  memset(&none, 0, sizeof(none));
  none.hdop_x100 = kBleHdopUnknown;
  ble_encode_location(none, location_bytes_);
}

BridgeContext Unit::context() const {
  BridgeContext ctx;
  ctx.continuous_listen = link_.continuous_listen();
  ctx.window_timeout_s = link_.offline_timeout_s();
  return ctx;
}

// ---------------------------------------------------------------------------
// Vuelta del loop
// ---------------------------------------------------------------------------
void Unit::tick(uint32_t now_ms) {
  // Primera vuelta: dejar publicados valores iniciales validos (un READ no
  // devuelve basura aunque todavia no haya llegado ningun dato).
  if (!started_) {
    started_ = true;
    ble_->publish_location(location_bytes_);
    ++stats_.location_published;
    publish_status(now_ms);
    ble_connected_ = ble_->connected();
  }

  // La app se acaba de conectar: "enviar enseguida el ultimo valor conocido".
  const bool connected = ble_->connected();
  if (connected && !ble_connected_) {
    ble_->publish_location(location_bytes_);
    ++stats_.location_published;
    publish_status(now_ms);
  }
  ble_connected_ = connected;

  read_radio(now_ms);
  handle_ble_writes(now_ms);

  // Los poll(): sin ellos no hay offline, reintentos, timeouts ni antiguedad.
  if (link_.poll(now_ms)) publish_status(now_ms);  // el collar acaba de pasar a offline
  bridge_.poll(now_ms, context());

  // Refresco periodico de STATUS (solo con la app conectada).
  if (ble_->connected() && now_ms - last_status_ms_ >= kStatusRefreshMs) {
    publish_status(now_ms);
  }
}

// ---------------------------------------------------------------------------
// Radio -> enlace
// ---------------------------------------------------------------------------
void Unit::read_radio(uint32_t now_ms) {
  uint8_t chunk[kMaxFrameLen];
  for (uint8_t reads = 0; reads < kMaxRadioReadsPerTick; ++reads) {
    RxInfo info;
    info.rssi_dbm = 0;
    info.snr_db = 0;
    size_t n = radio_->read(chunk, sizeof(chunk), &info);
    if (n == 0) break;
    if (n > sizeof(chunk)) n = sizeof(chunk);  // defensa ante un driver defectuoso

    for (size_t i = 0; i < n; ++i) {
      if (!stream_.push(chunk[i])) stream_.reset();
      uint8_t frame[kMaxFrameLen];
      size_t flen = 0;
      while (stream_.next(frame, &flen)) {
        handle_frame(frame, flen, info, now_ms);
      }
    }
  }
}

void Unit::handle_frame(const uint8_t* buf, size_t len, const RxInfo& info, uint32_t now_ms) {
  Frame f;
  const DecodeStatus st = decode_frame(buf, len, dev_id_, &f);
  if (st != DecodeStatus::Ok) {
    ++stats_.rx_rejected;
    stats_.last_reject = st;
    return;
  }
  ++stats_.rx_frames;

  switch (f.type) {
    case FrameType::Telemetry: {
      const RxOutcome o = link_.on_telemetry(f.telemetry, info.rssi_dbm, info.snr_db, now_ms);
      if (o.result == RxResult::Accepted) publish_location(f.telemetry);
      if (o.result == RxResult::Accepted || o.online_changed) publish_status(now_ms);
      if (o.result == RxResult::Accepted) maybe_request_telemetry(now_ms);
      // Si el collar esta en ahorro, esta telemetria acaba de abrirle una ventana
      // de escucha: es el momento de mandarle el comando pendiente.
      bridge_.on_collar_telemetry(now_ms, context());
      break;
    }
    case FrameType::Ack: {
      const bool came_online = link_.on_ack(info.rssi_dbm, info.snr_db, now_ms);
      if (fw_request_pending_ && f.ack.cmd_id == fw_request_id_ && f.ack.cmd_code == kCmdRequestTelemetry) {
        fw_request_pending_ = false;  // es la respuesta a NUESTRO pedido: no es de la app
        ++stats_.telemetry_requests_acked;
      } else {
        bridge_.on_lora_ack(f.ack, now_ms);  // el ACK real es lo unico que confirma un comando
      }
      if (came_online) publish_status(now_ms);
      break;
    }
    case FrameType::Command:
      ++stats_.rx_ignored;  // los comandos van de la unidad al collar, nunca al reves
      break;
  }
}

// ---------------------------------------------------------------------------
// App -> puente
// ---------------------------------------------------------------------------
void Unit::handle_ble_writes(uint32_t now_ms) {
  for (uint8_t i = 0; i < kMaxBleWritesPerTick; ++i) {
    uint8_t buf[32];
    const size_t n = ble_->take_command_write(buf, sizeof(buf));
    if (n == 0) break;

    BleCommand cmd;
    if (ble_decode_command(buf, n, &cmd)) {
      bridge_.submit(cmd, now_ms);
      continue;
    }

    // Escritura mal formada (largo distinto de 5). Si trae al menos un cmd_id se
    // le contesta "no soportado" para que la app no espere para siempre; si no, no
    // hay a quien contestar. Nunca se ejecuta nada.
    ++stats_.ble_bad_writes;
    if (n >= 2) notify_ble_ack(rd_le16(buf), kBleResultUnsupported);
  }
}

// ---------------------------------------------------------------------------
// Publicacion hacia la app
// ---------------------------------------------------------------------------
// Se llama justo despues de aceptar una telemetria: el collar acaba de transmitir, asi que
// (si esta en ahorro) su ventana de escucha esta abierta ahora.
void Unit::maybe_request_telemetry(uint32_t now_ms) {
  uint8_t fw[3];
  if (link_.fw_version(fw)) return;                    // ya se conoce: nada que pedir
  if (fw_requests_ >= kMaxFwRequests) return;          // tope de intentos
  if (fw_requests_ > 0 && (now_ms - last_fw_request_ms_) < kFwRequestRetryMs) return;

  Command c;
  memset(&c, 0, sizeof(c));
  c.cmd_id = bridge_.reserve_lora_id();
  c.cmd_code = kCmdRequestTelemetry;
  c.plen = 0;
  uint8_t frame[kMaxFrameLen];
  const size_t n = encode_command(dev_id_, c, frame, sizeof(frame));
  if (n == 0) return;  // inalcanzable con PLEN = 0

  ++fw_requests_;  // cuenta aunque la radio falle: el tope acota el trabajo pase lo que pase
  last_fw_request_ms_ = now_ms;
  fw_request_id_ = c.cmd_id;
  fw_request_pending_ = true;
  ++stats_.telemetry_requests_sent;
  send_lora(frame, n);
}

void Unit::publish_location(const Telemetry& t) {
  BleLocation loc;
  // ts = 0: la unidad no tiene reloj con fecha (desconocido), a confirmar con la catedra.
  if (!ble_location_from_telemetry(t, 0, &loc)) return;  // ya paso telemetry_is_plausible: no deberia fallar
  ble_encode_location(loc, location_bytes_);
  ble_->publish_location(location_bytes_);
  ++stats_.location_published;
}

void Unit::publish_status(uint32_t now_ms) {
  const bool has = link_.has_data();
  BleStatus s;
  s.battery_pct = has ? ble_battery_from_lora(link_.last().battery_pct) : kBleBatteryUnknown;
  s.rssi_dbm = link_.rssi_dbm();
  s.snr_db = link_.snr_db();
  s.collar_online = link_.online();
  s.seq = status_seq_++;  // propio y monotonico: un reinicio del collar no hace que la nube descarte
  s.age_s = has ? ble_age_seconds(link_.last().fix_age_s, link_.seconds_since_data(now_ms))
                : kBleAgeMax;

  uint8_t bytes[kBleStatusLen];
  ble_encode_status(s, bytes);
  ble_->publish_status(bytes);
  ++stats_.status_published;
  last_status_ms_ = now_ms;
}

// ---------------------------------------------------------------------------
// IBridgeOutput
// ---------------------------------------------------------------------------
void Unit::send_lora(const uint8_t* frame, size_t len) {
  // Si la radio no la acepta no se hace nada especial: el puente ya reintenta
  // y, si nunca sale, el comando termina en "sin respuesta" (3), no pendiente.
  if (radio_->send(frame, len)) {
    ++stats_.radio_tx_ok;
    stats_.radio_tx_fail_streak = 0;
  } else {
    ++stats_.radio_tx_failed;
    ++stats_.radio_tx_fail_streak;
  }
}

void Unit::notify_ble_ack(uint16_t ble_cmd_id, uint8_t result) {
  BleAck a;
  a.cmd_id = ble_cmd_id;
  a.result = result;
  uint8_t bytes[kBleAckLen];
  ble_encode_ack(a, bytes);
  ble_->notify_command_ack(bytes);
}

void Unit::interval_confirmed(uint16_t seconds) { link_.set_report_interval_s(seconds); }

}  // namespace ob
