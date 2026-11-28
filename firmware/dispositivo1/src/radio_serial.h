// RadioSim de la especificacion: las tramas viajan crudas por el puerto serie del Nano
// (115200 8N1). Sirve para conectar el collar con una unidad simulada, propia o de otro grupo.
#pragma once

#include "radio.h"

class RadioSerial : public ob::IRadio {
 public:
  size_t read(uint8_t* buf, size_t cap, ob::RxInfo* info) override;
  bool send(const uint8_t* frame, size_t len) override;
};
