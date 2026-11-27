// Parser de flujo de bytes con re-sincronizacion (para RadioSim por puerto serie).
//
// Regla de la especificacion: buscar SYNC (AA 55), leer LEN (offset 4), validar
// 12 <= LEN <= 64, juntar LEN bytes y verificar el CRC. Si el CRC falla, se
// descarta SOLO el primer byte (0xAA) y se vuelve a buscar AA 55: un falso
// SYNC dentro de un payload no puede esconder una trama valida posterior.
//
// Este parser entrega tramas estructuralmente validas (sync, largo, CRC).
// La validacion completa (VER, TYPE, DEV_ID, TLV) la hace decode_frame().
//
// Uso:
//   stream.push(byte);
//   while (stream.next(frame, &len)) { decode_frame(frame, len, ...); }
//
// Para RadioLoRa (que entrega paquetes completos) no hace falta: se llama
// directamente a decode_frame().
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "frame_codec.h"

namespace ob {

struct StreamStats {
  uint32_t frames;         // tramas completas entregadas
  uint32_t dropped_bytes;  // bytes descartados mientras se buscaba sincronia
  uint32_t bad_len;        // candidatos con LEN fuera de rango
  uint32_t bad_crc;        // candidatos con CRC invalido
};

class FrameStream {
 public:
  FrameStream();

  // Agrega un byte. Devuelve false si el buffer esta lleno (no ocurre si se
  // vacia con next() despues de cada push).
  bool push(uint8_t b);

  // Si hay una trama completa y con CRC valido al frente del buffer, la copia
  // en `out` (capacidad >= kMaxFrameLen), la quita del buffer y devuelve true.
  bool next(uint8_t* out, size_t* out_len);

  void reset();
  const StreamStats& stats() const { return stats_; }

 private:
  void drop(size_t count);

  uint8_t buf_[kMaxFrameLen];
  size_t n_;
  StreamStats stats_;
};

}  // namespace ob
