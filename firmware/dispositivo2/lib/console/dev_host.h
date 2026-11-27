// DevHost: ejecuta los comandos de la consola de desarrollo sobre RadioSim y
// BleSim, y cuenta en texto lo que la unidad publica. Es lo que, en Wokwi,
// reemplaza a "una app por Bluetooth" y a "un collar por la radio".
//
// Esta pensado para que main.cpp sea casi vacio: toda la logica interesante
// vive aca (y se prueba en la PC); main solo mueve bytes de/hacia los puertos.
//
// La salida va por IConsoleOut (en la placa: Serial.println; en los tests, un
// buffer), asi no depende de Arduino.
#pragma once

#include <stdint.h>

#include "ble_sim.h"
#include "console.h"
#include "radio_sim.h"
#include "supervisor.h"
#include "unit.h"

namespace ob {

class IConsoleOut {
 public:
  virtual ~IConsoleOut() {}
  virtual void line(const char* text) = 0;  // una linea (puede traer saltos internos)
};

class DevHost {
 public:
  // `allow_collar_sim`: si es false, los comandos que fingen ser el collar
  // (tel, reboot, ack, rx) se rechazan. En una compilacion de produccion no
  // deben poder inyectar tramas.
  // Opcional: muestra los contadores del Supervisor en `status`.
  void set_supervisor(const Supervisor* s) { sup_ = s; }

  DevHost(uint16_t dev_id, RadioSim* radio, BleSim* ble, const Unit* unit, IConsoleOut* out,
          bool allow_collar_sim);

  void execute(const ConsoleCmd& cmd);

  // Cuenta lo que la "app" recibio desde la ultima vez (LOCATION, STATUS, COMMAND_ACK).
  // Llamar despues de cada Unit::tick().
  void print_new_notifications();

  // Describe una trama que la unidad acaba de transmitir por la radio (para que quien prueba
  // vea el CMD_ID de la RADIO, que es distinto del id de la app y hace falta para `ack`).
  void describe_sent_frame(const uint8_t* frame, size_t len);

 private:
  void say(const char* text) { out_->line(text); }
  void write_app_command(uint16_t id, uint8_t opcode, uint16_t arg);
  void feed_radio(const uint8_t* frame, size_t len, const char* what);
  void print_status();

  uint16_t dev_id_;
  RadioSim* radio_;
  BleSim* ble_;
  const Supervisor* sup_;
  const Unit* unit_;
  IConsoleOut* out_;
  bool allow_collar_sim_;

  uint16_t next_cmd_id_;
  uint32_t seen_location_notifies_;
  uint32_t seen_status_notifies_;
};

}  // namespace ob
