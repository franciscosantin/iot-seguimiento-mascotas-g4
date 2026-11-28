#include "command_handler.h"

#include "bytes.h"
#include "crc16.h"

namespace ob {

CommandHandler::CommandHandler(FindMe* find_me, uint16_t default_interval_s)
    : find_me_(find_me),
      interval_s_(default_interval_s),
      have_last_(false),
      last_id_(0),
      last_code_(0),
      last_plen_(0),
      last_params_crc_(0),
      last_result_(kAckOk),
      last_ms_(0) {}

bool CommandHandler::is_repeat(const Command& c, uint16_t params_crc, uint32_t now_ms) const {
  return have_last_ && c.cmd_id == last_id_ && c.cmd_code == last_code_ && c.plen == last_plen_ &&
         params_crc == last_params_crc_ && now_ms - last_ms_ < kRepeatWindowMs;
}

// ---- Catalogo comun de comandos (especificacion 3.5) ----
uint8_t CommandHandler::execute(const Command& c, uint32_t now_ms, CommandResult* r) {
  switch (c.cmd_code) {
    case kCmdSetInterval: {
      if (c.plen != 2) return kAckInvalidParam;
      const uint16_t seconds = rd_be16(c.params);
      if (seconds < kIntervalMinS || seconds > kIntervalMaxS) return kAckInvalidParam;
      interval_s_ = seconds;
      r->interval_changed = true;
      return kAckOk;
    }
    case kCmdFindMe:
      if (c.plen != 1 || c.params[0] > kFindMeMaxS) return kAckInvalidParam;
      find_me_->start(c.params[0], now_ms);
      return kAckOk;
    case kCmdRequestTelemetry:
      if (c.plen != 0) return kAckInvalidParam;
      r->telemetry_requested = true;
      return kAckOk;
    default:
      return kAckUnsupported;
  }
}

CommandResult CommandHandler::handle(const Command& c, uint32_t now_ms) {
  CommandResult r;
  r.ack.cmd_id = c.cmd_id;
  r.ack.cmd_code = c.cmd_code;
  r.repeated = false;
  r.interval_changed = false;
  r.telemetry_requested = false;

  const uint16_t params_crc = crc16_ccitt_false(c.params, c.plen);
  if (is_repeat(c, params_crc, now_ms)) {
    r.repeated = true;
    r.ack.result = last_result_;
    return r;
  }

  r.ack.result = execute(c, now_ms, &r);

  have_last_ = true;
  last_id_ = c.cmd_id;
  last_code_ = c.cmd_code;
  last_plen_ = c.plen;
  last_params_crc_ = params_crc;
  last_result_ = r.ack.result;
  last_ms_ = now_ms;
  return r;
}

}  // namespace ob
