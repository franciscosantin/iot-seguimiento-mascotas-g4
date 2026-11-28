// Radio de la consola de desarrollo: lo que el collar transmite se muestra en hexadecimal
// en el monitor serie, y recibe los bytes que la consola le inyecta.
#pragma once

#include "frame_codec.h"
#include "radio.h"

class RadioConsole : public ob::IRadio {
 public:
  RadioConsole() : len_(0), pos_(0) {}

  // Bytes "recibidos por radio". Lo que no entra se pierde, como en una radio real.
  void inject(const uint8_t* data, size_t n);

  size_t read(uint8_t* buf, size_t cap, ob::RxInfo* info) override;
  bool send(const uint8_t* frame, size_t len) override;

 private:
  uint8_t rx_[ob::kMaxFrameLen];
  uint8_t len_;
  uint8_t pos_;
};
