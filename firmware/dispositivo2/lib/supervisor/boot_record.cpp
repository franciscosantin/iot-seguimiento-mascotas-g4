#include "boot_record.h"

namespace ob {

const char* reset_cause_name(ResetCause c) {
  switch (c) {
    case ResetCause::PowerOn: return "encendido";
    case ResetCause::Software: return "reinicio-por-software";
    case ResetCause::Watchdog: return "watchdog";
    case ResetCause::Panic: return "error-fatal";
    case ResetCause::Brownout: return "baja-tension";
    case ResetCause::Other: break;
  }
  return "otra";
}

BootRecord boot_update(const BootRecord& prev, ResetCause cause) {
  BootRecord r;
  r.magic = kBootMagic;
  r.rapid_restarts = 0;
  r.last_reason = 0;
  r.reserved[0] = 0;
  r.reserved[1] = 0;
  r.last_uptime_s = 0;
  if (cause == ResetCause::PowerOn || prev.magic != kBootMagic) return r;

  r.last_reason = prev.last_reason;
  if (prev.last_uptime_s < kRapidRestartUptimeS) {
    r.rapid_restarts = (prev.rapid_restarts == 255) ? 255 : static_cast<uint8_t>(prev.rapid_restarts + 1);
  }
  return r;
}

}  // namespace ob
