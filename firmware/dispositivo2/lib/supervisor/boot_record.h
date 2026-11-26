// Registro de arranques: detecta una unidad que se reinicia en bucle.
//
// El registro vive en memoria que SOBREVIVE a un reinicio (no a un corte de
// energia). Con el, el arranque sabe cuantos reinicios "rapidos" seguidos hubo
// (la corrida anterior duro menos de kRapidRestartUptimeS). Si son demasiados, el
// Supervisor deja de reiniciar por motivos "blandos" (memoria, radio) y queda en
// modo degradado: mejor una unidad con la radio caida pero predecible que un
// bucle de reinicios que ademas hace sonar el buzzer.
//
// Logica pura: el hardware (src/hw_system.cpp) solo guarda y lee la estructura.
#pragma once

#include <stdint.h>

namespace ob {

constexpr uint32_t kBootMagic = 0x0B1D0001u;
constexpr uint32_t kRapidRestartUptimeS = 60;
constexpr uint8_t kMaxRapidRestarts = 3;

enum class ResetCause : uint8_t { PowerOn, Software, Watchdog, Panic, Brownout, Other };

struct BootRecord {
  uint32_t magic;
  uint8_t rapid_restarts;   // reinicios rapidos SEGUIDOS (saturado en 255)
  uint8_t last_reason;      // RestartReason del ultimo reinicio pedido por el firmware (0 = ninguno)
  uint8_t reserved[2];
  uint32_t last_uptime_s;   // ultimo latido de la corrida anterior
};

// Nombre corto para el registro de diagnostico (sin datos del usuario).
const char* reset_cause_name(ResetCause c);

// Calcula el registro de ESTE arranque a partir del que dejo el anterior.
//  - Encendido de energia, o registro invalido (memoria con basura): se empieza de cero.
//  - Si la corrida anterior duro menos de kRapidRestartUptimeS: un rapido mas.
//  - Si duro mas: la racha se corta (era un hecho aislado).
BootRecord boot_update(const BootRecord& prev, ResetCause cause);

// true si ya hubo demasiados reinicios rapidos seguidos.
inline bool boot_is_degraded(const BootRecord& r) { return r.rapid_restarts >= kMaxRapidRestarts; }

}  // namespace ob
