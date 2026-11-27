#include "frame_stream.h"

#include <string.h>

#include "bytes.h"
#include "crc16.h"

namespace ob {

FrameStream::FrameStream() { reset(); }

void FrameStream::reset() {
  n_ = 0;
  memset(&stats_, 0, sizeof(stats_));
}

void FrameStream::drop(size_t count) {
  if (count >= n_) {
    n_ = 0;
    return;
  }
  memmove(buf_, buf_ + count, n_ - count);
  n_ -= count;
}

bool FrameStream::push(uint8_t b) {
  if (n_ >= kMaxFrameLen) return false;
  buf_[n_++] = b;
  return true;
}

bool FrameStream::next(uint8_t* out, size_t* out_len) {
  while (n_ > 0) {
    if (buf_[0] != kSync0) {
      drop(1);
      ++stats_.dropped_bytes;
      continue;
    }
    if (n_ < 2) return false;  // falta confirmar el segundo byte de SYNC
    if (buf_[1] != kSync1) {
      drop(1);
      ++stats_.dropped_bytes;
      continue;
    }
    if (n_ < 5) return false;  // falta LEN

    const size_t len = buf_[4];
    if (len < kMinFrameLen || len > kMaxFrameLen) {
      ++stats_.bad_len;
      drop(1);
      ++stats_.dropped_bytes;
      continue;
    }
    if (n_ < len) return false;  // trama incompleta: esperar mas bytes

    const uint16_t crc_rx = rd_be16(buf_ + len - 2);
    if (crc_rx != crc16_ccitt_false(buf_ + 2, len - 4)) {
      ++stats_.bad_crc;
      drop(1);  // solo el 0xAA: puede haber una trama valida adentro
      ++stats_.dropped_bytes;
      continue;
    }

    memcpy(out, buf_, len);
    *out_len = len;
    drop(len);
    ++stats_.frames;
    return true;
  }
  return false;
}

}  // namespace ob
