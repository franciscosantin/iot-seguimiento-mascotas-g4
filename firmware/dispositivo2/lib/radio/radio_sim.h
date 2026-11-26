// RadioSim: radio simulada EN MEMORIA, sin Arduino y sin memoria dinamica.
//
// Sirve de "cable" entre el mundo y la unidad:
//   - el mundo (un collar simulado, o el puerto serie en Wokwi) mete bytes con
//     feed(); la unidad los lee por IRadio::read();
//   - lo que la unidad transmite queda en una cola y se retira con take_sent()
//     (en Wokwi, quien integre lo escribe al puerto serie).
// Asi la logica no sabe si hay un puerto serie real, y se puede probar entera en
// la PC. El codigo que toca `Serial` es una capa fina aparte (todavia pendiente).
//
// Tambien permite inyectar fallas (que el envio falle) para probar la tolerancia.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "frame_codec.h"
#include "radio.h"

namespace ob {

constexpr size_t kRadioSimRxCapacity = 256;  // bytes pendientes de leer
constexpr uint8_t kRadioSimTxSlots = 8;      // tramas transmitidas pendientes de retirar

class RadioSim : public IRadio {
 public:
  RadioSim();

  // ---- Lado "mundo" ----
  // Mete bytes recibidos. Devuelve cuantos entraron; si no hay lugar, el resto
  // se pierde y se cuenta en rx_overflow() (una radio real tambien pierde).
  size_t feed(const uint8_t* data, size_t len);
  void set_link_quality(int8_t rssi_dbm, int8_t snr_db);
  void set_send_fails(bool fails);  // inyeccion de fallas: send() devuelve false

  // Retira la trama transmitida mas antigua (FIFO). false si no hay.
  bool take_sent(uint8_t* out, size_t cap, size_t* len);
  uint8_t sent_pending() const { return tx_count_; }
  uint32_t sent_total() const { return sent_total_; }
  uint32_t rx_overflow() const { return rx_overflow_; }
  uint32_t tx_overflow() const { return tx_overflow_; }

  // ---- IRadio ----
  size_t read(uint8_t* buf, size_t cap, RxInfo* info) override;
  bool send(const uint8_t* frame, size_t len) override;

 private:
  uint8_t rx_[kRadioSimRxCapacity];
  size_t rx_head_;
  size_t rx_count_;
  int8_t rssi_dbm_;
  int8_t snr_db_;
  bool send_fails_;

  uint8_t tx_[kRadioSimTxSlots][kMaxFrameLen];
  size_t tx_len_[kRadioSimTxSlots];
  uint8_t tx_head_;
  uint8_t tx_count_;

  uint32_t sent_total_;
  uint32_t rx_overflow_;
  uint32_t tx_overflow_;
};

}  // namespace ob
