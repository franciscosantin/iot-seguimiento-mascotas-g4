// Pegamento con el ESP32 para el Supervisor: watchdog de hardware, memoria libre,
// reinicio y el registro de arranques (en memoria RTC, que sobrevive a un reinicio).
// En `make check-main` se reemplaza por tools/arduino_stub/hw_system_fake.cpp.
#pragma once

#include "boot_record.h"
#include "system.h"

namespace ob {

// Activa el watchdog de hardware (la primera vez) y entrega el ISystem real.
ISystem* hw_system();

// Registro de ESTE arranque (se calcula una sola vez a partir del anterior).
BootRecord hw_boot_record();
ResetCause hw_reset_cause();

}  // namespace ob
