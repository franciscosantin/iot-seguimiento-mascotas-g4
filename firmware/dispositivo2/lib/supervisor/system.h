// ISystem: lo que el Supervisor necesita de la placa (watchdog, memoria, reinicio).
// En el ESP32 lo implementa src/hw_system.cpp; en la PC, SystemSim.
#pragma once

#include <stdint.h>

namespace ob {

// Por que la unidad se reinicia a si misma (queda registrado para diagnosticar
// despues del arranque: nunca incluye datos del usuario).
enum class RestartReason : uint8_t {
  None = 0,
  LowHeap = 1,    // la memoria libre se mantuvo por debajo del piso
  RadioDead = 2,  // la radio no volvio a funcionar tras varios intentos de recuperarla
};

class ISystem {
 public:
  virtual ~ISystem() {}
  // "Estoy vivo": si no se llama dentro del plazo del watchdog de hardware, la placa se reinicia sola.
  virtual void feed_watchdog() = 0;
  virtual uint32_t free_heap_bytes() = 0;
  // Reinicia la placa. En hardware no vuelve; en SystemSim solo anota.
  virtual void restart(RestartReason why) = 0;
  // Latido cada tanto con el tiempo encendida: queda guardado en memoria que
  // sobrevive a un reinicio, para saber si el ultimo arranque duro poco.
  virtual void heartbeat(uint32_t uptime_s) = 0;
};

class SystemSim : public ISystem {
 public:
  SystemSim() : heap(100000), feeds(0), restarts(0), last_reason(RestartReason::None), last_heartbeat_s(0), heartbeats(0) {}
  void feed_watchdog() override { ++feeds; }
  uint32_t free_heap_bytes() override { return heap; }
  void restart(RestartReason why) override { ++restarts; last_reason = why; }
  void heartbeat(uint32_t s) override { last_heartbeat_s = s; ++heartbeats; }
  uint32_t heap;
  uint32_t feeds;
  uint32_t restarts;
  RestartReason last_reason;
  uint32_t last_heartbeat_s;
  uint32_t heartbeats;
};

}  // namespace ob
