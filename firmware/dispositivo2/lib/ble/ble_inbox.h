// BleWriteInbox: cola de las escrituras que la app hace en COMMAND.
//
// La escritura llega desde la pila Bluetooth (en la placa real, otra tarea del
// sistema) y la lee el loop(). Esta clase es solo la cola, SIN bloqueos propios:
// quien la use desde dos tareas (BleNimBLE) debe rodear cada llamada con una
// seccion critica. Asi la cola se prueba en la PC y el bloqueo queda en una linea
// de la capa de hardware.
//
// Tamano fijo, sin memoria dinamica. Una escritura mas larga que kBleInboxMaxWrite
// se guarda recortada (el largo real no es el de un COMMAND valido, asi que la
// unidad la rechazara igual); si la cola esta llena la escritura se pierde y se cuenta.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ob {

constexpr uint8_t kBleInboxSlots = 4;
constexpr size_t kBleInboxMaxWrite = 32;

class BleWriteInbox {
 public:
  BleWriteInbox();

  // false si no hay lugar (se cuenta en dropped()).
  bool push(const uint8_t* data, size_t len);
  // Entrega la mas antigua (hasta `cap` bytes). 0 si no hay.
  size_t pop(uint8_t* buf, size_t cap);
  // Descarta lo pendiente (al desconectarse la app).
  void clear();

  uint8_t count() const { return count_; }
  uint32_t dropped() const { return dropped_; }
  uint32_t truncated() const { return truncated_; }

 private:
  uint8_t data_[kBleInboxSlots][kBleInboxMaxWrite];
  size_t len_[kBleInboxSlots];
  uint8_t head_;
  uint8_t count_;
  uint32_t dropped_;
  uint32_t truncated_;
};

}  // namespace ob
