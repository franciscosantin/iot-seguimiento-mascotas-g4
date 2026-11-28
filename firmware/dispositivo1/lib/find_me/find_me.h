// Aviso sonoro y luminoso del collar (FIND_ME): se apaga solo al vencer y nunca supera 60 s.
// No toca pines: informa si la salida debe estar encendida segun un patron intermitente.
#pragma once

#include <stdint.h>

namespace ob {

constexpr uint8_t kFindMeMaxS = 60;
constexpr uint16_t kFindMeBeepOnMs = 200;
constexpr uint16_t kFindMeBeepPeriodMs = 400;

class FindMe {
 public:
  FindMe();

  // Inicia el aviso por `seconds`, o reemplaza el tiempo restante si ya sonaba. 0 lo apaga.
  void start(uint8_t seconds, uint32_t now_ms);
  void stop();

  // Apaga el aviso si ya vencio. Llamar en cada vuelta del loop.
  void update(uint32_t now_ms);

  bool active() const { return active_; }
  bool output_on(uint32_t now_ms) const;
  uint8_t remaining_s(uint32_t now_ms) const;

 private:
  bool active_;
  uint32_t start_ms_;
  uint32_t duration_ms_;
};

}  // namespace ob
