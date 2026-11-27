#include "collar_link.h"

#include <string.h>

namespace ob {

CollarLink::CollarLink() {
  memset(&last_, 0, sizeof(last_));
  has_data_ = false;
  data_stale_ = false;
  last_data_ms_ = 0;
  online_ = false;
  last_rx_ms_ = 0;
  rssi_dbm_ = 0;
  snr_db_ = 0;
  interval_known_ = false;
  interval_s_ = 0;
  fw_known_ = false;
  memset(fw_, 0, sizeof(fw_));
  memset(history_, 0, sizeof(history_));
  history_count_ = 0;
  history_next_ = 0;
  have_last_seq_ = false;
  last_seq_ = 0;
  memset(&stats_, 0, sizeof(stats_));
}

// Cualquier trama valida del collar prueba que el enlace funciona.
// Devuelve true si eso hizo pasar al collar de offline a online.
bool CollarLink::touch(int8_t rssi_dbm, int8_t snr_db, uint32_t now_ms) {
  last_rx_ms_ = now_ms;
  rssi_dbm_ = rssi_dbm;
  snr_db_ = snr_db;
  const bool changed = !online_;
  online_ = true;
  return changed;
}

bool CollarLink::seen_recently(uint16_t seq) const {
  for (uint8_t i = 0; i < history_count_; ++i) {
    if (history_[i] == seq) return true;
  }
  return false;
}

// Historial circular de tamano fijo: al llenarse pisa el mas viejo.
void CollarLink::remember(uint16_t seq) {
  history_[history_next_] = seq;
  history_next_ = static_cast<uint8_t>((history_next_ + 1) % kSeqHistorySize);
  if (history_count_ < kSeqHistorySize) ++history_count_;
}

void CollarLink::clear_history() {
  history_count_ = 0;
  history_next_ = 0;
}

// Trazabilidad: distingue perdidas (SEQ salta hacia adelante) de retrocesos.
// La resta se hace en 16 bits: funciona aunque SEQ de la vuelta (65535 -> 0).
// Tras un reinicio have_last_seq_ vale false (se borra en on_telemetry), asi que
// la primera trama nueva no se compara con una secuencia de antes del reinicio.
void CollarLink::count_gap(uint16_t seq) {
  if (have_last_seq_) {
    const uint16_t gap = static_cast<uint16_t>(seq - last_seq_ - 1);
    if (gap == 0) {
      // consecutivo: nada se perdio
    } else if (gap < 32768) {
      stats_.lost += gap;
    } else {
      ++stats_.out_of_order;
    }
  }
  last_seq_ = seq;
  have_last_seq_ = true;
}

RxOutcome CollarLink::on_telemetry(const Telemetry& t, int8_t rssi_dbm, int8_t snr_db,
                                   uint32_t now_ms) {
  RxOutcome out;
  out.result = RxResult::Accepted;
  out.online_changed = touch(rssi_dbm, snr_db, now_ms);

  // Trama bien formada pero con datos imposibles o contradictorios: el enlace
  // esta vivo (ya se anoto arriba) pero la trama NO produce ningun otro efecto.
  // Esta comprobacion va ANTES de tocar nada: una trama REINICIO invalida no
  // puede dejar el estado a medio reiniciar.
  if (!telemetry_is_plausible(t)) {
    ++stats_.invalid;
    if (t.reserved_bits_set()) ++stats_.reserved_flag_frames;
    if (t.reboot() && !t.has_fw_version) ++stats_.reboot_without_fw_frames;
    out.result = RxResult::InvalidData;
    return out;
  }

  if (t.reboot()) {
    // El collar se reinicio: su SEQ vuelve a empezar y su intervalo vuelve al
    // valor por defecto. Se borra el historial, la referencia de secuencia
    // anterior y el intervalo. La version de firmware (que pudo cambiar) la trae
    // esta misma trama: telemetry_is_plausible() exige FW_VERSION con REINICIO.
    clear_history();
    have_last_seq_ = false;
    interval_known_ = false;
    ++stats_.reboot_frames;
  }

  if (seen_recently(t.seq)) {
    ++stats_.duplicates;
    out.result = RxResult::Duplicate;
    return out;
  }

  count_gap(t.seq);
  remember(t.seq);

  last_ = t;
  has_data_ = true;
  data_stale_ = false;
  last_data_ms_ = now_ms;
  ++stats_.accepted;

  if (t.has_fw_version) {
    fw_known_ = true;
    fw_[0] = t.fw_major;
    fw_[1] = t.fw_minor;
    fw_[2] = t.fw_patch;
  }
  return out;
}

bool CollarLink::on_ack(int8_t rssi_dbm, int8_t snr_db, uint32_t now_ms) {
  return touch(rssi_dbm, snr_db, now_ms);
}

void CollarLink::set_report_interval_s(uint16_t seconds) {
  if (seconds < 5 || seconds > 3600) return;
  interval_known_ = true;
  interval_s_ = seconds;
}

uint32_t CollarLink::offline_timeout_s() const {
  if (interval_known_) {
    const uint32_t t = 2u * interval_s_ + 30u;
    return (t < kOfflineMinS) ? kOfflineMinS : t;
  }
  return power_save() ? kOfflineUnknownPowerSaveS : kOfflineUnknownNormalS;
}

bool CollarLink::poll(uint32_t now_ms) {
  // Si pasaron mas de 65535 s sin dato, la antiguedad queda fija en "saturada".
  // Se anota ahora, mientras la resta de uint32 todavia es confiable.
  if (has_data_ && !data_stale_ && (now_ms - last_data_ms_) / 1000u >= kDataStaleAfterS) {
    data_stale_ = true;
  }

  if (!online_) return false;
  const uint32_t elapsed_ms = now_ms - last_rx_ms_;
  if (elapsed_ms >= offline_timeout_s() * 1000u) {
    online_ = false;
    return true;  // se informa UNA sola vez
  }
  return false;
}

uint32_t CollarLink::seconds_since_data(uint32_t now_ms) const {
  if (!has_data_ || data_stale_) return kSecondsUnknown;
  return (now_ms - last_data_ms_) / 1000u;
}

bool CollarLink::fw_version(uint8_t out[3]) const {
  if (!fw_known_) return false;
  memcpy(out, fw_, 3);
  return true;
}

}  // namespace ob
