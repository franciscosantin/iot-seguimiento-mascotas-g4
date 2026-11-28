// Radio de mentira para las pruebas: guarda lo que el collar transmite y le entrega los
// bytes que la prueba inyecta. Permite hacer fallar el envio y la recuperacion.
#pragma once

#include <string.h>

#include "frame_codec.h"
#include "radio.h"

struct FakeRadio : public ob::IRadio {
  static const size_t kMaxSent = 64;

  uint8_t rx[512];
  size_t rx_len = 0;
  size_t rx_pos = 0;

  uint8_t sent[kMaxSent][ob::kMaxFrameLen];
  size_t sent_len[kMaxSent];
  size_t sent_count = 0;
  size_t taken = 0;

  bool send_fails = false;
  bool recover_ok = true;
  unsigned recover_calls = 0;

  void feed(const uint8_t* data, size_t n) {
    if (rx_pos == rx_len) rx_pos = rx_len = 0;
    if (n > sizeof(rx) - rx_len) n = sizeof(rx) - rx_len;
    memcpy(rx + rx_len, data, n);
    rx_len += n;
  }

  // Retira la trama transmitida mas antigua que todavia no se retiro.
  bool take(uint8_t* out, size_t* n) {
    if (taken >= sent_count) return false;
    *n = sent_len[taken];
    memcpy(out, sent[taken], *n);
    ++taken;
    return true;
  }

  size_t read(uint8_t* buf, size_t cap, ob::RxInfo*) override {
    size_t n = 0;
    while (n < cap && rx_pos < rx_len) buf[n++] = rx[rx_pos++];
    return n;
  }

  bool send(const uint8_t* frame, size_t len) override {
    if (send_fails || len > ob::kMaxFrameLen || sent_count >= kMaxSent) return false;
    memcpy(sent[sent_count], frame, len);
    sent_len[sent_count++] = len;
    return true;
  }

  bool recover() override {
    ++recover_calls;
    if (recover_ok) send_fails = false;
    return recover_ok;
  }
};
