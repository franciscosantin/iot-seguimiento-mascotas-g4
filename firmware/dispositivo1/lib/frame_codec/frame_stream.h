// Extrae tramas de un flujo de bytes: busca AA 55, lee LEN, junta la trama y verifica el CRC.
// Si el CRC falla descarta un solo byte y vuelve a buscar, como pide la especificacion.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "frame_codec.h"

namespace ob {

struct StreamStats {
  uint32_t frames;
  uint32_t dropped_bytes;
  uint32_t bad_len;
  uint32_t bad_crc;
};

class FrameStream {
 public:
  FrameStream();

  // Agrega un byte. Devuelve false si el buffer esta lleno.
  bool push(uint8_t b);

  // Si hay una trama completa con CRC valido la copia en `out` (64 bytes) y devuelve true.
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
