// Ayudante SOLO para tests: arma una trama de telemetria byte por byte, sin
// validar nada, y le pone un CRC correcto. Sirve para fabricar tramas que
// encode_telemetry() (estricto al enviar) se negaria a producir, y asi probar
// que el receptor las trata bien.
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "bytes.h"
#include "crc16.h"

namespace ob {

// `tlvs` son bytes ya armados ([T][L][V...]...) que se pegan tal cual.
// Devuelve el largo total de la trama.
static inline size_t raw_telemetry(uint8_t* out, uint16_t dev_id, uint16_t seq, uint8_t flags,
                                   int32_t lat_e6, int32_t lon_e6, uint8_t battery,
                                   uint16_t fix_age, const uint8_t* tlvs, size_t tlv_len) {
  out[0] = 0xAA;
  out[1] = 0x55;
  out[2] = 0x01;
  out[3] = 0x01;  // telemetria
  out[4] = 0;     // LEN: se completa abajo
  wr_be16(out + 5, dev_id);
  wr_be16(out + 7, seq);
  out[9] = flags;
  wr_be32(out + 10, static_cast<uint32_t>(lat_e6));
  wr_be32(out + 14, static_cast<uint32_t>(lon_e6));
  out[18] = battery;
  wr_be16(out + 19, fix_age);
  if (tlv_len > 0) memcpy(out + 21, tlvs, tlv_len);
  const size_t total = 21 + tlv_len + 2;
  out[4] = static_cast<uint8_t>(total);
  wr_be16(out + total - 2, crc16_ccitt_false(out + 2, total - 4));
  return total;
}

}  // namespace ob
