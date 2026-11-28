// Atiende los comandos de la unidad: valida los parametros, aplica el efecto y arma el ACK.
// Recuerda el ultimo comando para no ejecutar dos veces una retransmision (idempotencia).
#pragma once

#include <stdint.h>

#include "find_me.h"
#include "frame_codec.h"

namespace ob {

constexpr uint16_t kIntervalMinS = 5;
constexpr uint16_t kIntervalMaxS = 3600;

// Una trama igual a la anterior dentro de esta ventana es una retransmision.
constexpr uint32_t kRepeatWindowMs = 10000;

struct CommandResult {
  Ack ack;
  bool repeated;
  bool interval_changed;
  bool telemetry_requested;
};

class CommandHandler {
 public:
  CommandHandler(FindMe* find_me, uint16_t default_interval_s);

  CommandResult handle(const Command& c, uint32_t now_ms);

  uint16_t interval_s() const { return interval_s_; }

 private:
  bool is_repeat(const Command& c, uint16_t params_crc, uint32_t now_ms) const;
  uint8_t execute(const Command& c, uint32_t now_ms, CommandResult* r);

  FindMe* find_me_;
  uint16_t interval_s_;

  // ---- Ultimo comando atendido ----
  bool have_last_;
  uint8_t last_id_;
  uint8_t last_code_;
  uint8_t last_plen_;
  uint16_t last_params_crc_;
  uint8_t last_result_;
  uint32_t last_ms_;
};

}  // namespace ob
