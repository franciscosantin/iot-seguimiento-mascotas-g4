// BleSim: Bluetooth simulado EN MEMORIA (la app es el test).
//
// Hace de "celular": se conecta, escribe en COMMAND y recibe las notificaciones.
// No modela radio ni emparejamiento: modela el CONTRATO que la unidad debe cumplir
// (que se publique, que no se pierdan escrituras, que sin conexion no haya
// notificaciones). Sin memoria dinamica.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ble.h"

namespace ob {

constexpr uint8_t kBleSimWriteSlots = 4;   // escrituras de la app pendientes
constexpr size_t kBleSimWriteMax = 32;     // bytes guardados por escritura
constexpr uint8_t kBleSimAckSlots = 8;     // COMMAND_ACK pendientes de retirar

class BleSim : public IBle {
 public:
  BleSim();

  // ---- Lado "app" ----
  void set_connected(bool connected);
  // Escribe en COMMAND. false si no hay conexion o la cola esta llena (en BLE
  // real la app recibiria un error de escritura).
  bool write_command(const uint8_t* data, size_t len);
  // Retira el COMMAND_ACK notificado mas antiguo (FIFO). false si no hay.
  bool take_ack(uint8_t out[kBleAckLen]);
  uint8_t acks_pending() const { return ack_count_; }

  // Valor actual de las caracteristicas (lo que un READ devolveria).
  bool has_location() const { return has_location_; }
  bool has_status() const { return has_status_; }
  const uint8_t* location_value() const { return location_; }
  const uint8_t* status_value() const { return status_; }

  // Contadores: solo cuentan lo que realmente se notifico (con alguien conectado).
  uint32_t location_notifies() const { return location_notifies_; }
  uint32_t status_notifies() const { return status_notifies_; }
  uint32_t ack_notifies() const { return ack_notifies_; }
  uint32_t acks_lost() const { return acks_lost_; }  // ack sin nadie conectado o cola llena

  // ---- IBle ----
  bool connected() const override { return connected_; }
  void publish_location(const uint8_t data[kBleLocationLen]) override;
  void publish_status(const uint8_t data[kBleStatusLen]) override;
  void notify_command_ack(const uint8_t data[kBleAckLen]) override;
  size_t take_command_write(uint8_t* buf, size_t cap) override;

 private:
  bool connected_;

  uint8_t location_[kBleLocationLen];
  uint8_t status_[kBleStatusLen];
  bool has_location_;
  bool has_status_;

  uint8_t writes_[kBleSimWriteSlots][kBleSimWriteMax];
  size_t write_len_[kBleSimWriteSlots];
  uint8_t write_head_;
  uint8_t write_count_;

  uint8_t acks_[kBleSimAckSlots][kBleAckLen];
  uint8_t ack_head_;
  uint8_t ack_count_;

  uint32_t location_notifies_;
  uint32_t status_notifies_;
  uint32_t ack_notifies_;
  uint32_t acks_lost_;
};

}  // namespace ob
