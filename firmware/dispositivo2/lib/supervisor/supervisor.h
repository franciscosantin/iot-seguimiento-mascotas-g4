// Supervisor: mantiene la unidad funcionando en una operacion larga.
//
// Hace cuatro cosas, todas con tiempo inyectado (`now_ms`) y sin Arduino:
//  1. Alimenta el watchdog de hardware en cada vuelta: si el loop se cuelga, la
//     placa se reinicia sola (Recuperacion).
//  2. Vigila la RADIO: si los envios fallan varias veces seguidas, o el
//     autodiagnostico del modulo falla, intenta reinicializarlo (con pausa entre
//     intentos). Si tras kMaxRecoverAttempts sigue muerta, reinicia la unidad.
//  3. Vigila la MEMORIA: si la memoria libre queda por debajo de un piso varias
//     revisiones seguidas, reinicia antes de quedarse sin memoria (Estabilidad).
//  4. Mide cuanto tarda cada vuelta del loop (un loop lento deja a la radio sin
//     leer) y la cuenta, para diagnostico.
//
// Para no entrar en un bucle de reinicios, si el arranque ya fue degradado (muchos
// reinicios rapidos seguidos, ver boot_record.h) NO reinicia por motivos blandos:
// los cuenta y sigue funcionando con lo que tenga.
#pragma once

#include <stdint.h>

#include "radio.h"
#include "system.h"
#include "unit.h"

namespace ob {

constexpr uint32_t kSlowLoopMs = 500;               // una vuelta mas lenta que esto se cuenta
constexpr uint32_t kCheckIntervalMs = 10000;        // cada cuanto se revisa memoria y radio
constexpr uint32_t kMinFreeHeapBytes = 20000;       // piso de memoria libre
constexpr uint8_t kLowHeapChecksToRestart = 3;      // revisiones seguidas por debajo del piso
constexpr uint32_t kRadioFailStreakToRecover = 3;   // envios fallidos seguidos
constexpr uint32_t kRecoverBackoffMs = 5000;        // pausa entre intentos de recuperar la radio
constexpr uint8_t kMaxRecoverAttempts = 3;          // intentos antes de reiniciar la unidad

struct SupervisorStats {
  uint32_t slow_loops;
  uint32_t max_loop_ms;
  uint32_t min_free_heap;       // la menor memoria libre vista
  uint32_t radio_recoveries;    // veces que se intento reinicializar la radio
  uint32_t radio_recover_failed;
  uint32_t restarts_requested;
  uint32_t restarts_suppressed;  // reinicios que se evitaron por estar en modo degradado
};

class Supervisor {
 public:
  // `degraded`: boot_is_degraded() del arranque actual.
  Supervisor(ISystem* sys, IRadio* radio, bool degraded);

  // Llamar en CADA vuelta del loop, despues de Unit::tick().
  void tick(uint32_t now_ms, const UnitStats& unit);

  bool degraded() const { return degraded_; }
  const SupervisorStats& stats() const { return stats_; }

 private:
  void periodic_checks(uint32_t now_ms, const UnitStats& unit);
  void check_radio(uint32_t now_ms, const UnitStats& unit);
  void check_heap();
  void request_restart(RestartReason why);

  ISystem* sys_;
  IRadio* radio_;
  bool degraded_;

  bool started_;
  uint32_t last_tick_ms_;
  uint32_t last_check_ms_;

  uint32_t fail_base_;        // radio_tx_failed en el ultimo intento de recuperacion
  uint32_t ok_base_;          // radio_tx_ok en el ultimo intento de recuperacion
  bool recovered_once_;
  uint32_t last_recover_ms_;
  uint8_t recover_attempts_;
  bool radio_unhealthy_;      // el autodiagnostico fallo y todavia no se recupero
  bool health_trouble_;       // el ultimo intento de recuperacion fue por el autodiagnostico
  uint8_t low_heap_checks_;
  bool restart_requested_;

  SupervisorStats stats_;
};

}  // namespace ob
