// Ui: maneja la pantalla, el LED y el buzzer a partir del estado de la unidad.
//
// Las tres salidas son interfaces (IDisplay, ILed, IBuzzer): en el ESP32 las
// implementan los pines reales; en la PC, simuladores que registran lo ocurrido.
// Ui no usa Arduino ni lee el reloj: recibe `now_ms` y resta uint32 sin signo.
//
// Decisiones (requisitos no funcionales y limites del hardware):
//  - El OLED va por I2C y redibujarlo entero tarda decenas de ms: se redibuja
//    solo si el texto CAMBIO y no mas de una vez cada kUiMinRedrawMs, para no
//    robarle tiempo a la lectura de la radio (Estabilidad).
//  - Aun sin cambios se repinta cada kUiForceRedrawMs: si el display se
//    desconecta o se corrompe, se recupera solo (Recuperacion).
//  - Todo sonido es un patron finito y corto; un evento nuevo reemplaza al que
//    suena. Nunca queda el buzzer encendido por una falla (Estado seguro).
#pragma once

#include <stdint.h>

#include "ui_model.h"

namespace ob {

class Unit;  // unit.h

class IDisplay {
 public:
  virtual ~IDisplay() {}
  virtual void draw(const UiScreen& screen) = 0;
};
class ILed {
 public:
  virtual ~ILed() {}
  virtual void set(bool on) = 0;
};
class IBuzzer {
 public:
  virtual ~IBuzzer() {}
  virtual void set(bool on) = 0;
};

constexpr uint32_t kUiMinRedrawMs = 500;
constexpr uint32_t kUiForceRedrawMs = 10000;

struct UiStats {
  uint32_t redraws;
  uint32_t sounds_started;
};

class Ui {
 public:
  // `buzzer_enabled` = false lo silencia (configurable); el LED y la pantalla siguen.
  Ui(IDisplay* display, ILed* led, IBuzzer* buzzer, bool buzzer_enabled);

  // Llamar en cada vuelta del loop con el estado actual.
  void update(const UiInput& in);

  const UiStats& stats() const { return stats_; }
  const UiScreen& screen() const { return screen_; }
  bool sounding() const { return playing_; }

 private:
  void detect_events(const UiInput& in);
  void start_sound(SoundEvent e, uint32_t now_ms);
  void play(uint32_t now_ms);
  void stop_sound();
  void update_display(const UiInput& in);
  void update_led(const UiInput& in);

  IDisplay* display_;
  ILed* led_;
  IBuzzer* buzzer_;
  bool buzzer_enabled_;

  // pantalla
  UiScreen screen_;     // ultimo texto calculado
  bool drawn_;          // ya se dibujo alguna vez
  UiScreen drawn_screen_;
  uint32_t last_draw_ms_;

  // led
  bool led_known_;
  bool led_level_;

  // eventos
  bool seen_input_;
  bool prev_online_;
  bool offline_sound_given_;
  uint32_t last_offline_sound_ms_;
  CmdPhase prev_phase_;
  uint32_t prev_cmd_changed_ms_;
  uint16_t prev_cmd_id_;

  // sonido en curso
  bool playing_;
  SoundPattern pattern_;
  uint8_t step_;
  bool step_on_;
  uint32_t step_start_ms_;
  uint32_t sound_start_ms_;

  UiStats stats_;
};

// Resume el estado de la unidad en lo que la UI necesita.
UiInput make_ui_input(const Unit& unit, bool ble_connected, uint32_t now_ms);

// ---- Simuladores (para pruebas y para Wokwi sin hardware) ----
class DisplaySim : public IDisplay {
 public:
  DisplaySim() : draws(0) { last.line[0][0] = '\0'; }
  void draw(const UiScreen& s) override { last = s; ++draws; }
  UiScreen last;
  uint32_t draws;
};
class LedSim : public ILed {
 public:
  LedSim() : on(false), changes(0), writes(0) {}
  void set(bool v) override { ++writes; if (v != on) ++changes; on = v; }
  bool on;
  uint32_t changes;  // cuantas veces cambio de nivel
  uint32_t writes;   // cuantas veces se escribio el pin (aunque fuera el mismo nivel)
};
class BuzzerSim : public IBuzzer {
 public:
  BuzzerSim() : on(false), rising_edges(0) {}
  void set(bool v) override { if (v && !on) ++rising_edges; on = v; }
  bool on;
  uint32_t rising_edges;  // cuantos pitidos empezaron
};

}  // namespace ob
