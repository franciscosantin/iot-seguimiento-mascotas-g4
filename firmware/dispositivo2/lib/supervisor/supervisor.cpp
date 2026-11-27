#include "supervisor.h"

#include <string.h>

namespace ob {

Supervisor::Supervisor(ISystem* sys, IRadio* radio, bool degraded)
    : sys_(sys),
      radio_(radio),
      degraded_(degraded),
      started_(false),
      last_tick_ms_(0),
      last_check_ms_(0),
      fail_base_(0),
      ok_base_(0),
      recovered_once_(false),
      last_recover_ms_(0),
      recover_attempts_(0),
      radio_unhealthy_(false),
      health_trouble_(false),
      low_heap_checks_(0),
      restart_requested_(false) {
  memset(&stats_, 0, sizeof(stats_));
  stats_.min_free_heap = 0xFFFFFFFFu;
}

void Supervisor::tick(uint32_t now_ms, const UnitStats& unit) {
  if (!started_) {
    started_ = true;
    last_check_ms_ = now_ms;
    sys_->heartbeat(now_ms / 1000u);  // deja registrado que arranco (aunque se cuelgue enseguida)
  } else {
    const uint32_t gap = now_ms - last_tick_ms_;  // uint32 sin signo: sigue bien al dar la vuelta millis()
    if (gap > stats_.max_loop_ms) stats_.max_loop_ms = gap;
    if (gap > kSlowLoopMs) ++stats_.slow_loops;
  }
  last_tick_ms_ = now_ms;

  if (now_ms - last_check_ms_ >= kCheckIntervalMs) {
    last_check_ms_ = now_ms;
    periodic_checks(now_ms, unit);
  } else {
    // La radio con envios fallando se atiende sin esperar a la revision periodica.
    check_radio(now_ms, unit);
  }

  if (!restart_requested_) sys_->feed_watchdog();  // si se pidio reiniciar, se deja de alimentar
}

void Supervisor::periodic_checks(uint32_t now_ms, const UnitStats& unit) {
  sys_->heartbeat(now_ms / 1000u);
  radio_unhealthy_ = !radio_->healthy();
  // Si el problema era el autodiagnostico y ya pasa, la radio se recupero.
  if (!radio_unhealthy_ && health_trouble_) {
    health_trouble_ = false;
    recover_attempts_ = 0;
  }
  check_heap();
  check_radio(now_ms, unit);
}

void Supervisor::check_heap() {
  const uint32_t free_bytes = sys_->free_heap_bytes();
  if (free_bytes < stats_.min_free_heap) stats_.min_free_heap = free_bytes;
  if (free_bytes < kMinFreeHeapBytes) {
    if (++low_heap_checks_ >= kLowHeapChecksToRestart) request_restart(RestartReason::LowHeap);
  } else {
    low_heap_checks_ = 0;
  }
}

void Supervisor::check_radio(uint32_t now_ms, const UnitStats& unit) {
  // Un envio exitoso despues del ultimo intento prueba que la radio funciona.
  if (recovered_once_ && unit.radio_tx_ok != ok_base_) {
    recover_attempts_ = 0;
    ok_base_ = unit.radio_tx_ok;
  }

  // Envios fallando: solo cuentan las fallas POSTERIORES al ultimo intento de
  // recuperacion (si no, una racha vieja dispararia intentos sin parar sin que
  // nadie vuelva a transmitir).
  const bool failing = unit.radio_tx_fail_streak >= kRadioFailStreakToRecover &&
                       (unit.radio_tx_failed - fail_base_) >= kRadioFailStreakToRecover;
  if (!failing && !radio_unhealthy_) return;

  if (recovered_once_ && (now_ms - last_recover_ms_) < kRecoverBackoffMs) return;  // pausa entre intentos

  if (recover_attempts_ >= kMaxRecoverAttempts) {
    request_restart(RestartReason::RadioDead);
    return;
  }

  health_trouble_ = radio_unhealthy_;
  ++recover_attempts_;
  ++stats_.radio_recoveries;
  const bool ok = radio_->recover();
  if (!ok) ++stats_.radio_recover_failed;
  recovered_once_ = true;
  last_recover_ms_ = now_ms;
  fail_base_ = unit.radio_tx_failed;
  ok_base_ = unit.radio_tx_ok;
  radio_unhealthy_ = !radio_->healthy();
}

void Supervisor::request_restart(RestartReason why) {
  if (restart_requested_) return;
  if (degraded_) {
    ++stats_.restarts_suppressed;  // ya hubo demasiados reinicios rapidos: no se entra en bucle
    return;
  }
  ++stats_.restarts_requested;
  restart_requested_ = true;
  sys_->restart(why);
}

}  // namespace ob
