#include "collar.h"

#include <string.h>

namespace ob {

namespace {

// true si `now_ms` ya alcanzo a `at_ms`, tambien cuando millis() dio la vuelta.
bool reached(uint32_t now_ms, uint32_t at_ms) { return now_ms - at_ms < 0x80000000u; }

}  // namespace

Collar::Collar(const CollarConfig& cfg, IRadio* radio, uint16_t random_seed)
    : cfg_(cfg),
      radio_(radio),
      handler_(&find_me_, cfg.default_interval_s),
      started_(false),
      seq_(0),
      reboot_frames_left_(kRebootFrames),
      telemetry_requested_(false),
      telemetry_at_ms_(0),
      rng_(random_seed != 0 ? random_seed : 0xACE1),
      ack_pending_(false),
      ack_since_ms_(0),
      tx_fail_streak_(0),
      recover_at_ms_(0) {
  memset(&pending_ack_, 0, sizeof(pending_ack_));
  memset(&stats_, 0, sizeof(stats_));
}

// ---- Una vuelta: recibir, confirmar, informar. El ACK sale siempre antes que la telemetria ----
void Collar::tick(uint32_t now_ms, const GpsReading& gps, uint8_t battery_pct) {
  if (!started_) {
    started_ = true;
    telemetry_at_ms_ = now_ms;
    recover_at_ms_ = now_ms;
  }
  find_me_.update(now_ms);
  read_radio(now_ms);

  if (ack_pending_ && now_ms - ack_since_ms_ >= cfg_.ack_delay_ms) send_ack();
  if (!ack_pending_ && (telemetry_requested_ || reached(now_ms, telemetry_at_ms_))) {
    send_telemetry(now_ms, gps, battery_pct);
  }
  maintain_radio(now_ms);
}

// ---- Recepcion: todo byte de la radio es una entrada no confiable ----
void Collar::read_radio(uint32_t now_ms) {
  uint8_t chunk[16];
  uint8_t frame[kMaxFrameLen];
  for (uint8_t i = 0; i < kRadioReadsPerTick; ++i) {
    const size_t n = radio_->read(chunk, sizeof(chunk), nullptr);
    if (n == 0) return;
    for (size_t k = 0; k < n; ++k) {
      stream_.push(chunk[k]);
      size_t len = 0;
      while (stream_.next(frame, &len)) handle_frame(frame, len, now_ms);
    }
  }
}

void Collar::handle_frame(const uint8_t* buf, size_t len, uint32_t now_ms) {
  Frame f;
  if (decode_frame(buf, len, cfg_.dev_id, &f) != DecodeStatus::Ok || f.type != FrameType::Command) {
    ++stats_.rx_discarded;
    return;
  }
  if (ack_pending_) send_ack();

  const CommandResult r = handler_.handle(f.command, now_ms);
  pending_ack_ = r.ack;
  ack_pending_ = true;
  ack_since_ms_ = now_ms;

  if (r.repeated) {
    ++stats_.commands_repeated;
    return;
  }
  if (r.ack.result == kAckOk) {
    ++stats_.commands_executed;
  } else {
    ++stats_.commands_rejected;
  }
  if (r.telemetry_requested) telemetry_requested_ = true;
  if (r.interval_changed) telemetry_at_ms_ = now_ms + next_period_ms();
}

// ---- Transmision ----
void Collar::send_ack() {
  uint8_t out[kMinFrameLen];
  const size_t n = encode_ack(cfg_.dev_id, pending_ack_, out, sizeof(out));
  ack_pending_ = false;
  if (n > 0 && radio_->send(out, n)) {
    ++stats_.acks_sent;
    tx_fail_streak_ = 0;
  } else {
    ++stats_.tx_failed;
    if (tx_fail_streak_ < 255) ++tx_fail_streak_;
  }
}

void Collar::send_telemetry(uint32_t now_ms, const GpsReading& gps, uint8_t battery_pct) {
  Telemetry t;
  memset(&t, 0, sizeof(t));
  t.seq = seq_;

  const bool in_range = gps.lat_e6 >= -kMaxLatE6 && gps.lat_e6 <= kMaxLatE6 &&
                        gps.lon_e6 >= -kMaxLonE6 && gps.lon_e6 <= kMaxLonE6;
  const bool fix = gps.has_position && gps.age_ms < kFixFreshMs && in_range;

  t.flags = kFlagContinuousListen;
  if (fix) {
    t.flags |= gps.is_3d ? 2 : 1;
    t.lat_e6 = gps.lat_e6;
    t.lon_e6 = gps.lon_e6;
  }
  if (!gps.has_position) {
    t.fix_age_s = kFixAgeNever;
  } else {
    const uint32_t age_s = gps.age_ms / 1000;
    t.fix_age_s = age_s < kFixAgeNever ? static_cast<uint16_t>(age_s) : kFixAgeNever;
  }
  t.battery_pct = battery_pct <= 100 ? battery_pct : kBatteryUnknown;

  if (reboot_frames_left_ > 0) t.flags |= kFlagReboot;
  if (reboot_frames_left_ > 0 || telemetry_requested_) {
    t.has_fw_version = true;
    t.fw_major = cfg_.fw_major;
    t.fw_minor = cfg_.fw_minor;
    t.fw_patch = cfg_.fw_patch;
  }

  uint8_t out[kMaxFrameLen];
  const size_t n = encode_telemetry(cfg_.dev_id, t, out, sizeof(out));
  if (n > 0 && radio_->send(out, n)) {
    ++seq_;
    if (reboot_frames_left_ > 0) --reboot_frames_left_;
    telemetry_requested_ = false;
    telemetry_at_ms_ = now_ms + next_period_ms();
    tx_fail_streak_ = 0;
    ++stats_.telemetry_sent;
  } else {
    telemetry_at_ms_ = now_ms + kTxRetryMs;
    ++stats_.tx_failed;
    if (tx_fail_streak_ < 255) ++tx_fail_streak_;
  }
}

// ---- Recuperacion: la radio se reinicializa sola, con pausa entre intentos ----
void Collar::maintain_radio(uint32_t now_ms) {
  if (tx_fail_streak_ < kTxFailuresToRecover || !reached(now_ms, recover_at_ms_)) return;
  recover_at_ms_ = now_ms + kRadioRecoverEveryMs;
  ++stats_.radio_recoveries;
  if (radio_->recover()) tx_fail_streak_ = 0;
}

// ---- Periodo con desfase aleatorio: dos collares no chocan siempre en el mismo instante ----
uint16_t Collar::random16() {
  rng_ ^= static_cast<uint16_t>(rng_ << 7);
  rng_ ^= static_cast<uint16_t>(rng_ >> 9);
  rng_ ^= static_cast<uint16_t>(rng_ << 8);
  return rng_;
}

uint32_t Collar::next_period_ms() {
  const uint32_t base = static_cast<uint32_t>(handler_.interval_s()) * 1000;
  const uint32_t span = base / 100 * cfg_.jitter_pct;
  if (span == 0) return base;
  const uint32_t r = (static_cast<uint32_t>(random16()) << 16) | random16();
  return base - span + r % (2 * span + 1);
}

}  // namespace ob
