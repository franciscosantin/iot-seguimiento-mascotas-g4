// Reemplazo de src/hw_ui.cpp para `make check-main`: entrega simuladores en vez de pines.
#include "hw_ui.h"

namespace ob {
DisplaySim g_fake_display;
LedSim g_fake_led;
BuzzerSim g_fake_buzzer;
IDisplay* hw_display() { return &g_fake_display; }
ILed* hw_led() { return &g_fake_led; }
IBuzzer* hw_buzzer() { return &g_fake_buzzer; }
}  // namespace ob
