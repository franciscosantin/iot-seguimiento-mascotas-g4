// Reemplazo de src/hw_system.cpp para `make check-main`.
#include "hw_system.h"

namespace ob {
SystemSim g_fake_system;
ISystem* hw_system() { return &g_fake_system; }
BootRecord hw_boot_record() { return boot_update(BootRecord(), ResetCause::PowerOn); }
ResetCause hw_reset_cause() { return ResetCause::PowerOn; }
}  // namespace ob
