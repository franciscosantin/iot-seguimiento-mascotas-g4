// Unit: el "pegamento" de la unidad. Une las piezas ya probadas:
//
//   radio --bytes--> FrameStream --trama--> decode_frame --> CollarLink --> BLE (LOCATION/STATUS)
//   app --COMMAND--> CommandBridge --trama LoRa--> radio
//   collar --ACK--> CommandBridge --COMMAND_ACK--> BLE
//
// No usa Arduino: recibe IRadio e IBle y un `now_ms`. Asi se prueba entera en la
// PC con RadioSim y BleSim, y main.cpp queda reducido a "armar las piezas y
// llamar a tick() en cada vuelta del loop".
//
// tick() es el UNICO lugar que llama a los poll(): si alguien integra la unidad
// llamando a tick() periodicamente, ya queda garantizado que el enlace pasa a
// offline, que los comandos reintentan y vencen, y que la antiguedad se refresca.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ble.h"
#include "ble_codec.h"
#include "collar_link.h"
#include "command_bridge.h"
#include "frame_codec.h"
#include "frame_stream.h"
#include "radio.h"

namespace ob {

// Mientras haya una app conectada, STATUS se vuelve a publicar cada tanto para
// que `age_s` (que crece con el tiempo) no quede viejo. Sin app conectada no se
// publica nada periodico (eficiencia). DECISION DE DISENO a confirmar con la
// catedra: la especificacion no fija una frecuencia.
constexpr uint32_t kStatusRefreshMs = 10000;

// Cotas de trabajo por vuelta del loop: una radio que nunca deja de entregar
// bytes (o una app que escribe sin parar) no puede dejar sin tiempo al resto.
// REQUEST_TELEMETRY (comando comun 0x03): la unidad lo pide cuando aparece el collar
// y todavia no conoce su version de firmware (el collar la informa solo al reiniciarse).
// Acotado: como mucho kMaxFwRequests intentos, separados por kFwRequestRetryMs, para
// no gastar el canal de radio si el collar no contesta o no incluye FW_VERSION.
constexpr uint8_t kMaxFwRequests = 3;
constexpr uint32_t kFwRequestRetryMs = 30000;

constexpr uint8_t kMaxRadioReadsPerTick = 8;
constexpr uint8_t kMaxBleWritesPerTick = 4;

struct UnitStats {
  uint32_t rx_frames;      // tramas que decode_frame acepto
  uint32_t rx_rejected;    // tramas que decode_frame descarto (CRC bueno, resto no)
  uint32_t rx_ignored;     // tramas validas que la unidad no debe recibir (comandos)
  DecodeStatus last_reject;  // motivo del ultimo descarte (diagnostico)
  uint32_t ble_bad_writes;   // escrituras en COMMAND con largo distinto de 5
  uint32_t radio_tx_failed;  // la radio no pudo aceptar una trama
  uint32_t radio_tx_ok;      // la radio acepto una trama
  uint32_t radio_tx_fail_streak;  // fallas SEGUIDAS de envio (vuelve a 0 con un envio bueno)
  uint32_t telemetry_requests_sent;   // REQUEST_TELEMETRY enviados
  uint32_t telemetry_requests_acked;  // sus ACK (no se pasan al puente: no son de la app)
  uint32_t location_published;
  uint32_t status_published;
};

class Unit : private IBridgeOutput {
 public:
  // `first_lora_cmd_id`: ver CommandBridge (conviene distinto en cada arranque).
  Unit(uint16_t dev_id, IRadio* radio, IBle* ble, uint8_t first_lora_cmd_id);

  // Llamar en CADA vuelta del loop con millis().
  void tick(uint32_t now_ms);

  const CollarLink& link() const { return link_; }
  const CommandBridge& bridge() const { return bridge_; }
  const FrameStream& stream() const { return stream_; }
  const UnitStats& stats() const { return stats_; }

 private:
  void read_radio(uint32_t now_ms);
  void handle_frame(const uint8_t* buf, size_t len, const RxInfo& info, uint32_t now_ms);
  void handle_ble_writes(uint32_t now_ms);
  void maybe_request_telemetry(uint32_t now_ms);
  void publish_location(const Telemetry& t);
  void publish_status(uint32_t now_ms);
  BridgeContext context() const;

  // IBridgeOutput (lo que CommandBridge le pide a la unidad)
  void send_lora(const uint8_t* frame, size_t len) override;
  void notify_ble_ack(uint16_t ble_cmd_id, uint8_t result) override;
  void interval_confirmed(uint16_t seconds) override;

  uint16_t dev_id_;
  IRadio* radio_;
  IBle* ble_;

  CollarLink link_;
  CommandBridge bridge_;
  FrameStream stream_;

  bool started_;
  bool ble_connected_;      // estado visto en la vuelta anterior (para detectar conexiones nuevas)
  uint16_t status_seq_;     // contador PROPIO hacia la app (no el SEQ del collar)
  uint32_t last_status_ms_;

  // REQUEST_TELEMETRY propio
  uint8_t fw_requests_;
  uint32_t last_fw_request_ms_;
  bool fw_request_pending_;  // esperando el ACK
  uint8_t fw_request_id_;

  // Ultimos valores publicados: se vuelven a enviar tal cual cuando la app se conecta.
  uint8_t location_bytes_[kBleLocationLen];

  UnitStats stats_;
};

}  // namespace ob
