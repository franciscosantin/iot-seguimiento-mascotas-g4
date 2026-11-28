// IRadio: lo unico que el collar necesita de la radio. Interfaz de bytes, sin bloqueos,
// igual a la de la unidad. La implementan el puerto serie (RadioSim), la consola y el SX1278.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ob {

struct RxInfo {
  int8_t rssi_dbm;
  int8_t snr_db;
};

class IRadio {
 public:
  virtual ~IRadio() {}

  // Copia hasta `cap` bytes recibidos y devuelve cuantos copio (0 si no hay nada).
  virtual size_t read(uint8_t* buf, size_t cap, RxInfo* info) = 0;

  // Transmite una trama completa. Devuelve false si la radio no pudo aceptarla.
  virtual bool send(const uint8_t* frame, size_t len) = 0;

  virtual bool healthy() { return true; }

  // Reinicializa el modulo. Devuelve true si quedo operativo.
  virtual bool recover() { return true; }
};

}  // namespace ob
