// Collar: toda la logica del dispositivo 1. Transmite telemetria periodica, atiende los
// comandos de la unidad y contesta cada uno con un ACK. No usa Arduino: recibe la radio,
// el tiempo, la lectura del GPS y la bateria, y se prueba entera en la PC.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "command_handler.h"
#include "find_me.h"
#include "frame_codec.h"
#include "frame_stream.h"
#include "radio.h"

namespace ob {

// ---- Parametros de funcionamiento ----
constexpr uint8_t kRebootFrames = 3;            // tramas con REINICIO tras un reset
constexpr uint32_t kFixFreshMs = 5000;          // una posicion mas vieja ya no cuenta como fix
constexpr uint32_t kTxRetryMs = 1000;           // reintento de una telemetria que la radio rechazo
constexpr uint8_t kTxFailuresToRecover = 3;     // fallas seguidas antes de reinicializar la radio
constexpr uint32_t kRadioRecoverEveryMs = 5000;
constexpr uint8_t kRadioReadsPerTick = 8;       // tope de trabajo de recepcion por vuelta

struct CollarConfig {
  uint16_t dev_id;
  uint8_t fw_major, fw_minor, fw_patch;
  uint16_t default_interval_s;
  uint8_t jitter_pct;     // desfase aleatorio del periodo, en +/- por ciento (0 = sin desfase)
  uint16_t ack_delay_ms;  // espera antes de transmitir un ACK
};

// Ultima posicion valida que entrego el GPS y cuanto hace que la entrego.
struct GpsReading {
  bool has_position;
  bool is_3d;
  int32_t lat_e6;
  int32_t lon_e6;
  uint32_t age_ms;
};

struct CollarStats {
  uint32_t telemetry_sent;
  uint32_t acks_sent;
  uint32_t commands_executed;
  uint32_t commands_rejected;  // ACK distinto de OK
  uint32_t commands_repeated;  // retransmisiones: no se ejecutaron otra vez
  uint32_t rx_discarded;       // tramas con CRC valido que no eran para este collar
  uint32_t tx_failed;
  uint32_t radio_recoveries;
};

class Collar {
 public:
  Collar(const CollarConfig& cfg, IRadio* radio, uint16_t random_seed);

  // Llamar en cada vuelta del loop. `battery_pct`: 0..100, otro valor = desconocida.
  void tick(uint32_t now_ms, const GpsReading& gps, uint8_t battery_pct);

  // Estado que debe tener la salida del buzzer y del LED en este instante.
  bool alert_on(uint32_t now_ms) const { return find_me_.output_on(now_ms); }

  uint16_t interval_s() const { return handler_.interval_s(); }
  uint16_t next_seq() const { return seq_; }
  const FindMe& find_me() const { return find_me_; }
  const CollarStats& stats() const { return stats_; }
  const StreamStats& stream_stats() const { return stream_.stats(); }

 private:
  Collar(const Collar&);
  Collar& operator=(const Collar&);

  void read_radio(uint32_t now_ms);
  void handle_frame(const uint8_t* buf, size_t len, uint32_t now_ms);
  void send_ack();
  void send_telemetry(uint32_t now_ms, const GpsReading& gps, uint8_t battery_pct);
  void maintain_radio(uint32_t now_ms);
  uint32_t next_period_ms();
  uint16_t random16();

  CollarConfig cfg_;
  IRadio* radio_;
  FindMe find_me_;
  CommandHandler handler_;
  FrameStream stream_;

  // ---- Telemetria ----
  bool started_;
  uint16_t seq_;
  uint8_t reboot_frames_left_;
  bool telemetry_requested_;
  uint32_t telemetry_at_ms_;
  uint16_t rng_;

  // ---- ACK pendiente de transmitir ----
  bool ack_pending_;
  Ack pending_ack_;
  uint32_t ack_since_ms_;

  // ---- Salud de la radio ----
  uint8_t tx_fail_streak_;
  uint32_t recover_at_ms_;

  CollarStats stats_;
};

}  // namespace ob
