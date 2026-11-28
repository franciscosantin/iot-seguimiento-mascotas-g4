// CollarLink: la "memoria" de la unidad sobre el collar.
//
// Recibe las telemetrias y ACK que YA pasaron decode_frame() y decide:
//   - si una telemetria se acepta, es duplicada o trae datos absurdos;
//   - si el collar esta online u offline;
//   - cuanto hace que llego la ultima posicion;
//   - cuantas tramas se perdieron (trazabilidad).
//
// Logica pura: NO lee el reloj. Quien la usa le pasa `now_ms` (millis()).
// Todos los tiempos se restan como uint32 sin signo, asi que siguen bien
// cuando millis() da la vuelta (~49 dias).
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "frame_codec.h"

namespace ob {

// Cuantos SEQ validos recientes se recuerdan para detectar duplicados.
constexpr uint8_t kSeqHistorySize = 4;

// Valor devuelto por seconds_since_data() cuando no hay dato (o es demasiado viejo).
constexpr uint32_t kSecondsUnknown = 0xFFFFFFFFu;

// Criterio de collar_online (especificacion §4.5):
//   T_offline = max(2 x I + 30 s, 60 s)           si se conoce I (intervalo)
//   60 s (normal) / 360 s (ahorro)                si todavia no se conoce I
constexpr uint32_t kOfflineMinS = 60;
constexpr uint32_t kOfflineUnknownNormalS = 60;
constexpr uint32_t kOfflineUnknownPowerSaveS = 360;

// Despues de tanto tiempo sin dato, la antiguedad ya esta saturada (65535 s).
constexpr uint32_t kDataStaleAfterS = 65535;

enum class RxResult : uint8_t {
  Accepted,     // dato nuevo: se guardo
  Duplicate,    // SEQ igual a uno de los ultimos 4: se descarto
  InvalidData,  // trama bien formada pero con datos imposibles/contradictorios: se descarto
                // sin ningun efecto (salvo probar que el collar esta vivo)
};

struct RxOutcome {
  RxResult result;
  bool online_changed;  // true si esta trama hizo pasar al collar de offline a online
};

// Contadores de diagnostico y trazabilidad.
struct LinkStats {
  uint32_t accepted;
  uint32_t duplicates;
  uint32_t invalid;
  uint32_t reboot_frames;  // tramas aceptables con REINICIO = 1
  // De las tramas rechazadas (invalid), cuantas lo fueron por incumplir el contrato:
  uint32_t reserved_flag_frames;      // bits reservados de FLAGS en 1
  uint32_t reboot_without_fw_frames;  // REINICIO = 1 sin FW_VERSION
  uint32_t lost;           // telemetrias que se saltearon (huecos hacia adelante en SEQ)
  uint32_t out_of_order;   // SEQ que "retrocedio"
};

class CollarLink {
 public:
  CollarLink();

  // Telemetria que paso decode_frame(). rssi/snr son los de la radio.
  RxOutcome on_telemetry(const Telemetry& t, int8_t rssi_dbm, int8_t snr_db, uint32_t now_ms);

  // ACK valido del collar: prueba de vida. Devuelve true si cambio a online.
  bool on_ack(int8_t rssi_dbm, int8_t snr_db, uint32_t now_ms);

  // Llamar en cada vuelta del loop(). Devuelve true UNA vez, cuando el collar
  // pasa a offline (para avisar por BLE).
  bool poll(uint32_t now_ms);

  // Intervalo de reporte confirmado por el collar (ACK OK de SET_INTERVAL).
  // Valores fuera de 5..3600 se ignoran.
  void set_report_interval_s(uint16_t seconds);

  // ---- Consultas ----
  bool online() const { return online_; }
  bool has_data() const { return has_data_; }
  const Telemetry& last() const { return last_; }  // ultima telemetria ACEPTADA
  int8_t rssi_dbm() const { return rssi_dbm_; }
  int8_t snr_db() const { return snr_db_; }

  // Segundos desde la ultima telemetria aceptada, o kSecondsUnknown si nunca
  // hubo o si ya es tan vieja que la antiguedad esta saturada.
  uint32_t seconds_since_data(uint32_t now_ms) const;

  // true si la ULTIMA telemetria dijo que el collar escucha siempre. Sin datos
  // devuelve false (conservador: se asume que solo abre ventanas cortas).
  bool continuous_listen() const { return has_data_ && last_.continuous_listen(); }

  bool power_save() const { return has_data_ && last_.power_save(); }

  // Version de firmware del collar (TLV 0x01), la de la ultima trama aceptada que
  // la trajo. Toda trama REINICIO la trae (si no, se rechaza); false = aun no llego.
  bool fw_version(uint8_t out[3]) const;

  // T_offline vigente, en segundos.
  uint32_t offline_timeout_s() const;

  const LinkStats& stats() const { return stats_; }

 private:
  bool touch(int8_t rssi_dbm, int8_t snr_db, uint32_t now_ms);
  bool seen_recently(uint16_t seq) const;
  void remember(uint16_t seq);
  void clear_history();
  void count_gap(uint16_t seq);

  // Estado del collar
  Telemetry last_;
  bool has_data_;
  bool data_stale_;
  uint32_t last_data_ms_;  // cuando llego la ultima telemetria aceptada

  // Vida del enlace
  bool online_;
  uint32_t last_rx_ms_;  // cuando llego la ultima trama valida (de cualquier tipo)
  int8_t rssi_dbm_;
  int8_t snr_db_;

  // Intervalo de reporte
  bool interval_known_;
  uint16_t interval_s_;

  // Firmware del collar
  bool fw_known_;
  uint8_t fw_[3];

  // Duplicados y trazabilidad
  uint16_t history_[kSeqHistorySize];
  uint8_t history_count_;
  uint8_t history_next_;
  bool have_last_seq_;
  uint16_t last_seq_;

  LinkStats stats_;
};

}  // namespace ob
