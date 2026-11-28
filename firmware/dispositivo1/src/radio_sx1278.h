// Radio real: modulo LoRa SX1278 (Ra-01) con la libreria LoRa, configurado con los
// parametros fisicos comunes a todos los grupos. Compilado, sin probar en placa.
#pragma once

#include "radio.h"

class RadioSx1278 : public ob::IRadio {
 public:
  RadioSx1278() : ready_(false) {}

  bool begin();

  size_t read(uint8_t* buf, size_t cap, ob::RxInfo* info) override;
  bool send(const uint8_t* frame, size_t len) override;
  bool healthy() override { return ready_; }
  bool recover() override;

 private:
  bool ready_;
};
