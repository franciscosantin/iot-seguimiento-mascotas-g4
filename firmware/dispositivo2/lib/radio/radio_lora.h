// RadioLoRa: la radio REAL (SX1278) detras de la misma interfaz IRadio que RadioSim.
//
// La logica vive aca y se prueba en la PC con un chip falso (ILoRaChip):
//  - Half-duplex: una trama se transmite sin bloquear; mientras tanto no se recibe.
//    Si la unidad quiere transmitir con una transmision en curso, send() devuelve
//    false y el CommandBridge reintenta (no hay cola oculta que mienta).
//  - Antes de transmitir se vacia lo que ya llego (no se pierde un paquete por transmitir).
//  - Si el chip nunca avisa que termino de transmitir, vence un plazo y vuelve a escuchar
//    (la radio no se queda sorda para siempre).
//  - Los paquetes recibidos pasan por una cola FIFO de tamano fijo; lo que no cabe se
//    pierde y se cuenta. Un paquete mas largo que una trama valida se descarta y se cuenta.
//  - Autodiagnostico (healthy) y reinicializacion (recover) para el Supervisor.
//
// Sin memoria dinamica. El tiempo lo da `clock` (millis en la placa).
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "frame_codec.h"
#include "lora_chip.h"
#include "radio.h"

namespace ob {

constexpr uint8_t kLoRaRxQueueSlots = 4;      // paquetes pendientes de leer
constexpr uint32_t kLoRaTxTimeoutMs = 1000;   // SF7/125 kHz: una trama de 64 B dura ~0,1 s

struct RadioLoRaStats {
  uint32_t rx_packets;
  uint32_t rx_invalid;     // el chip entrego un paquete invalido (CRC de capa fisica)
  uint32_t rx_oversize;    // paquete mas largo que una trama valida
  uint32_t rx_overflow;    // paquete valido perdido por cola llena
  uint32_t tx_started;
  uint32_t tx_busy;        // send() rechazado porque ya habia una transmision
  uint32_t tx_timeouts;    // el chip no aviso el fin de la transmision a tiempo
  uint32_t chip_failures;  // el chip rechazo una operacion (start_receive / start_transmit)
};

class RadioLoRa : public IRadio {
 public:
  typedef uint32_t (*Clock)();

  RadioLoRa(ILoRaChip* chip, Clock clock);

  // Configura el chip y empieza a escuchar. false si el chip no contesta (queda
  // en estado de falla; el Supervisor llamara a recover()).
  bool begin();

  // ---- IRadio ----
  size_t read(uint8_t* buf, size_t cap, RxInfo* info) override;
  bool send(const uint8_t* frame, size_t len) override;
  bool healthy() override;
  bool recover() override;

  bool transmitting() const { return state_ == State::Tx; }
  bool failed() const { return state_ == State::Failed; }
  const RadioLoRaStats& stats() const { return stats_; }

 private:
  enum class State : uint8_t { Rx, Tx, Failed };

  void service();      // atiende el chip: fin de transmision, paquetes recibidos
  void drain_rx();     // pasa un paquete listo del chip a la cola
  void enter_rx();     // vuelve a escuchar; si el chip no puede, queda en falla
  void clear_queue();

  struct Packet {
    uint8_t data[kMaxFrameLen];
    uint8_t len;
    uint8_t offset;  // cuanto ya se entrego (read() puede entregar de a pedazos)
    int8_t rssi_dbm;
    int8_t snr_db;
  };

  ILoRaChip* chip_;
  Clock clock_;
  State state_;
  uint32_t tx_start_ms_;

  Packet queue_[kLoRaRxQueueSlots];
  uint8_t q_head_;
  uint8_t q_count_;

  RadioLoRaStats stats_;
};

}  // namespace ob
