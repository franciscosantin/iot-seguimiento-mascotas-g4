// IBle: lo unico que la unidad necesita del Bluetooth (el servicio GATT
// `ob.lora.unit`, perfil BLE v1). La unidad es el PERIFERICO; la app es el central.
//
// Los datos viajan ya codificados (bytes del perfil, little-endian): armarlos es
// trabajo de ble_codec, no de esta capa. Asi la implementacion real
// (BleNimBLE, pendiente) solo copia bytes a caracteristicas, y se puede
// reemplazar por BleSim para probar sin Bluetooth (Wokwi no simula BLE).
//
// Ninguna operacion bloquea.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ble_codec.h"

namespace ob {

class IBle {
 public:
  virtual ~IBle() {}

  // Hay un central (la app) conectado ahora. Solo hay uno a la vez.
  virtual bool connected() const = 0;

  // Actualiza el valor de la caracteristica (lo que un READ devolveria) y, si hay
  // alguien conectado y suscripto, notifica.
  virtual void publish_location(const uint8_t data[kBleLocationLen]) = 0;
  virtual void publish_status(const uint8_t data[kBleStatusLen]) = 0;

  // Notifica COMMAND_ACK. Si no hay nadie conectado, no hay a quien avisar.
  virtual void notify_command_ack(const uint8_t data[kBleAckLen]) = 0;

  // Entrega la escritura mas antigua que la app hizo en COMMAND (la ENTRADA NO
  // CONFIABLE: puede tener cualquier largo). Devuelve cuantos bytes copio en
  // `buf`, o 0 si no hay escrituras pendientes.
  virtual size_t take_command_write(uint8_t* buf, size_t cap) = 0;
};

}  // namespace ob
