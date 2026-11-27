// Salidas fisicas de la interfaz local (OLED, LED, buzzer). Es la UNICA parte de la
// UI que toca hardware: el resto (lib/ui) es logica pura probada en la PC.
//
// En el ESP32 las implementa src/hw_ui.cpp. En `make check-main` se reemplaza por
// tools/arduino_stub/hw_ui_fake.cpp, que entrega simuladores.
#pragma once

#include "ui.h"

namespace ob {

// Inicializan el hardware la primera vez y devuelven siempre el mismo objeto.
IDisplay* hw_display();
ILed* hw_led();
IBuzzer* hw_buzzer();

}  // namespace ob
