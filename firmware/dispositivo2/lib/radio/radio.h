// IRadio: lo unico que la unidad necesita de la radio LoRa.
//
// Es una interfaz de BYTES, no de tramas, porque hay dos radios muy distintas:
//   - RadioSim  (Wokwi / pruebas): los bytes llegan como un flujo serie, sin
//     limites de trama, con basura y cortes en cualquier lugar;
//   - RadioLoRa (placa real): entrega paquetes completos.
// La unidad siempre pasa lo que lee por FrameStream (que re-sincroniza), asi que
// no necesita saber cual de las dos tiene debajo. Eso permite cambiar de radio
// sin tocar la logica (modularidad, independencia del hardware).
//
// Ninguna operacion bloquea: la unidad llama a read() en cada vuelta del loop.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ob {

// Calidad del enlace de lo que acaba de leerse (la radio real la mide por paquete).
struct RxInfo {
  int8_t rssi_dbm;
  int8_t snr_db;
};

class IRadio {
 public:
  virtual ~IRadio() {}

  // Copia en `buf` hasta `cap` bytes recibidos y devuelve cuantos copio
  // (0 si no hay nada). Completa `info` si no es nullptr.
  virtual size_t read(uint8_t* buf, size_t cap, RxInfo* info) = 0;

  // Transmite UNA trama completa (ya con CRC). Devuelve false si la radio no
  // pudo aceptarla (ocupada, error, trama demasiado larga).
  virtual bool send(const uint8_t* frame, size_t len) = 0;

  // Autodiagnostico del modulo (la radio real puede leer un registro fijo; si
  // contesta cualquier otra cosa, el modulo se colgo o se desconecto). Una radio
  // simulada siempre esta sana. Lo consulta el Supervisor cada tanto.
  virtual bool healthy() { return true; }

  // Reinicializa el modulo sin reiniciar toda la unidad. true si quedo operativo.
  virtual bool recover() { return true; }
};

}  // namespace ob
