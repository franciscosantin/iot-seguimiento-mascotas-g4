// CloudBridge: en SIMULACION hace el papel de la app Ovenbird Smart (Wokwi no tiene Bluetooth).
//
//   unidad --(BleSim)--> CloudBridge --HTTPS--> Ovenbird Cloud --> backend / frontend
//   lo que la unidad publica por BLE  ->  POST /v1/ingest
//   GET /v1/bridge/commands           ->  COMMAND escrito en BleSim  ->  unidad -> LoRa -> collar
//   COMMAND_ACK real de la unidad     ->  POST /v1/bridge/commands/{id}/ack
//
// NO es parte del firmware real: la unidad real no habla con la nube (la app lo hace por ella).
// Se compila solo con CLOUD_SIM=1. La unidad (Unit) no sabe que existe: ve un "celular" conectado.
//
// Decisiones segun requisitos no funcionales:
//  - Nunca bloquea: HTTP asincrono (IHttp); un pedido a la vez.
//  - Memoria acotada: NO hay cola de reportes; si la nube tarda, el reporte pendiente se
//    reemplaza por el ultimo estado (lo viejo ya no sirve). Buffers fijos.
//  - Recuperacion: ante red/plataforma caida, espera creciente 2 s -> 60 s y vuelve sola.
//  - Estado seguro: si la nube rechaza el token (401/403) se APAGA en vez de insistir.
//  - Trazabilidad: seq creciente (hora Unix) y ts; no se repite aunque se reinicie la placa.
//  - Integridad / entradas no confiables: lo que llega de la nube se valida (id seguro,
//    rangos que valida la propia unidad); un reporte rechazado no se reenvia en bucle.
//  - Limite de la plataforma: maximo 1 reporte por segundo.
//  - Secretos: el token no pasa por esta clase.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ble_sim.h"
#include "cloud_json.h"
#include "dev_host.h"  // IConsoleOut
#include "http.h"

namespace ob {

struct CloudStats {
  uint32_t reports_ok;
  uint32_t reports_rejected;  // la nube dijo 4xx: dato descartado, no se reenvia
  uint32_t http_failures;     // sin respuesta / 5xx / 429 (se reintenta con espera)
  uint32_t cmds_received;
  uint32_t cmds_acked;
  uint32_t cmds_malformed;
};

class CloudBridge {
 public:
  // `seq_fallback`: punto de partida del seq si no hay hora (conviene un valor aleatorio).
  CloudBridge(IHttp* http, BleSim* ble, IConsoleOut* out, uint32_t seq_fallback);

  // Activa (hay token cargado) o apaga el puente. Al activar, "conecta" el celular simulado.
  void enable(bool on);
  bool enabled() const { return enabled_; }

  // Hora Unix UTC en segundos que conoce la placa (NTP); 0 = todavia no se sabe.
  void set_unix_time(uint32_t s) { unix_s_ = s; }

  void tick(uint32_t now_ms);

  const CloudStats& stats() const { return stats_; }
  size_t describe(char* buf, size_t cap) const;

 private:
  enum class Req : uint8_t { None, Ingest, Poll, Ack };
  enum class Cmd : uint8_t { None, WaitingUnit, AckReady };

  bool time_ok(uint32_t now) const;
  bool dirty() const;
  void check_unit_ack(uint32_t now);
  void on_response(uint32_t now, int status);
  void fail(uint32_t now);
  void auth_rejected(int status);
  bool start_ingest(uint32_t now);
  void start_poll(uint32_t now);
  void start_ack(uint32_t now);
  void issue_command(uint32_t now, const CloudCommand& c);
  void say(const char* t) { out_->line(t); }

  IHttp* http_;
  BleSim* ble_;
  IConsoleOut* out_;
  uint32_t seq_fallback_;

  bool enabled_;
  bool fresh_;
  bool drain_;  // se apago con un pedido en vuelo: hay que retirarlo antes de reusar IHttp
  uint32_t enabled_at_;
  uint32_t unix_s_;

  Req req_;
  uint32_t next_ingest_;
  uint32_t next_poll_;
  uint32_t backoff_until_;
  uint8_t fail_streak_;

  bool ever_sent_;
  uint32_t sent_loc_;
  uint32_t sent_st_;
  uint32_t build_loc_;  // contadores al armar el reporte en vuelo
  uint32_t build_st_;
  uint32_t last_seq_;
  uint32_t last_seq_sent_;

  Cmd cmd_;
  char cmd_id_[kCloudIdMax];
  uint16_t ble_id_;
  uint16_t next_ble_id_;
  uint32_t cmd_started_;
  bool ack_ok_;
  const char* ack_detail_;
  uint8_t ack_attempts_;

  CloudStats stats_;
  char body_[384];
  char resp_[512];
};

}  // namespace ob
