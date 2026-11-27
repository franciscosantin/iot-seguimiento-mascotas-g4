// Modelo de la interfaz local de la unidad (OLED + LED + buzzer).
//
// Variante "Buscar y guiar": la unidad debe mostrar con claridad el estado del
// collar y que tan reciente es su ultima posicion, y el resultado de la orden
// de hacer sonar el collar.
//
// Logica pura: convierte un "estado de la unidad" (UiInput) en texto para la
// pantalla, un patron de LED y sonidos. No toca ningun pin ni usa Arduino.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "collar_link.h"
#include "command_bridge.h"

namespace ob {

// OLED SSD1306 128x64 con fuente de 6x8 px: 21 columnas x 8 filas. Se usan 5 filas.
constexpr uint8_t kUiLines = 5;
constexpr uint8_t kUiCols = 21;

struct UiScreen {
  char line[kUiLines][kUiCols + 1];  // texto ASCII, rellenado con espacios, terminado en '\0'
  bool operator==(const UiScreen& o) const;
  bool operator!=(const UiScreen& o) const { return !(*this == o); }
};

// Cuanto se muestra el resultado de una orden ya terminada antes de borrarlo.
constexpr uint32_t kUiCommandResultShowMs = 10000;

// Estado de la unidad, ya "resumido". Lo arma make_ui_input() (ver ui.h).
struct UiInput {
  uint32_t now_ms;
  bool ble_connected;
  bool collar_online;
  bool has_data;
  uint32_t data_age_s;         // kSecondsUnknown si no hay dato o es demasiado viejo
  uint32_t offline_timeout_s;  // T_offline vigente (da la escala de "reciente")
  uint8_t fix;                 // FIX LoRa: 0 sin fix, 1 = 2D, 2 = 3D
  uint8_t battery_pct;         // 0..100, 0xFF desconocida
  int8_t rssi_dbm;
  LastCommand cmd;
};

// Que tan vieja es la posicion, relativa a lo que se espera del collar:
// T_offline ya depende del intervalo de reporte y del modo de ahorro, asi que
// "reciente" se adapta solo sin que la UI conozca el intervalo.
enum class Freshness : uint8_t {
  Unknown,  // no hay posicion
  Fresh,    // edad < T_offline / 2
  Aging,    // edad < T_offline
  Stale,    // edad >= T_offline (el collar ya se daria por caido)
};
Freshness ui_freshness(const UiInput& in);

// Antiguedad en texto corto: "12 s", "3 min", "5 h", ">1 d". Devuelve cuantos chars escribio.
size_t ui_format_age(uint32_t seconds, char* out, size_t cap);

// Arma las 5 filas. Nunca desborda: cada fila se recorta a 21 columnas.
void ui_render(const UiInput& in, UiScreen* out);

// ---- LED de estado (un solo LED: la unidad tiene uno) ----
//   Solid     collar online y posicion reciente con fix  -> "todo bien"
//   SlowBlink collar online pero posicion que envejece o sin fix
//   FastBlink collar offline o sin datos
enum class LedPattern : uint8_t { Solid, SlowBlink, FastBlink };
LedPattern ui_led_pattern(const UiInput& in);
bool ui_led_level(LedPattern p, uint32_t now_ms);  // parpadeo derivado del reloj, sin estado

// ---- Sonidos ----
enum class SoundEvent : uint8_t {
  None,
  CommandOk,      // 1 pitido corto: el collar confirmo
  CommandFailed,  // 3 pitidos cortos: rechazada, ocupada o sin respuesta
  CollarOffline,  // 1 pitido largo (con tiempo minimo entre avisos: ver kOfflineSoundMinGapMs)
};

// El collar que vuelve a estar online NO suena (se ve en pantalla y LED): con un enlace inestable en el
// borde del alcance pitaria sin parar. El aviso de offline tampoco se repite antes de este tiempo.
constexpr uint32_t kOfflineSoundMinGapMs = 60000;

struct SoundStep {
  uint16_t on_ms;
  uint16_t off_ms;
};
constexpr uint8_t kMaxSoundSteps = 3;
struct SoundPattern {
  SoundStep step[kMaxSoundSteps];
  uint8_t steps;
};
// Todo patron es FINITO y dura menos de kMaxSoundTotalMs: nunca hay un sonido
// que quede sonando por una falla (estado seguro).
constexpr uint32_t kMaxSoundTotalMs = 1500;
SoundPattern ui_sound_pattern(SoundEvent e);

}  // namespace ob
