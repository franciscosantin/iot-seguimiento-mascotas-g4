// BLE real (NimBLE-Arduino) para la unidad: servicio GATT `ob.lora.unit`, perfil v1.
// Implementa IBle. La logica que se puede probar en la PC esta aparte (lib/ble/ble_profile,
// lib/ble/ble_inbox); esto es solo el pegamento con la libreria y NO SE PROBO con hardware.
// Solo se compila con UNIT_REAL_HW=1.
#pragma once

#include "ble.h"
#include "config.h"

#if UNIT_REAL_HW

#include "ble_inbox.h"

class NimBLECharacteristic;

namespace ob {

class BleNimBLE : public IBle {
 public:
  BleNimBLE();
  // Crea el servicio, las caracteristicas y empieza a publicitar. false si falla.
  bool begin();

  bool connected() const override { return connected_; }
  void publish_location(const uint8_t data[kBleLocationLen]) override;
  void publish_status(const uint8_t data[kBleStatusLen]) override;
  void notify_command_ack(const uint8_t data[kBleAckLen]) override;
  size_t take_command_write(uint8_t* buf, size_t cap) override;

  // Llamados desde las callbacks de la pila (otra tarea del sistema).
  void on_connect_(uint16_t conn_handle, bool* reject);
  void on_disconnect_();
  void on_write_(const uint8_t* data, size_t len);

 private:
  volatile bool connected_;
  BleWriteInbox inbox_;  // compartida entre la tarea BLE y loop(): siempre dentro de la seccion critica
  NimBLECharacteristic* location_;
  NimBLECharacteristic* status_;
  NimBLECharacteristic* ack_;
};

}  // namespace ob

#endif  // UNIT_REAL_HW
