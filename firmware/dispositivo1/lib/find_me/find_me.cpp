// Los tiempos se restan sin signo, asi que el resultado sigue bien cuando millis() da la vuelta.
#include "find_me.h"

namespace ob {

FindMe::FindMe() : active_(false), start_ms_(0), duration_ms_(0) {}

void FindMe::start(uint8_t seconds, uint32_t now_ms) {
  if (seconds == 0) {
    stop();
    return;
  }
  if (seconds > kFindMeMaxS) seconds = kFindMeMaxS;
  active_ = true;
  start_ms_ = now_ms;
  duration_ms_ = static_cast<uint32_t>(seconds) * 1000;
}

void FindMe::stop() { active_ = false; }

void FindMe::update(uint32_t now_ms) {
  if (active_ && now_ms - start_ms_ >= duration_ms_) active_ = false;
}

bool FindMe::output_on(uint32_t now_ms) const {
  if (!active_) return false;
  const uint32_t elapsed = now_ms - start_ms_;
  if (elapsed >= duration_ms_) return false;
  return elapsed % kFindMeBeepPeriodMs < kFindMeBeepOnMs;
}

uint8_t FindMe::remaining_s(uint32_t now_ms) const {
  if (!active_) return 0;
  const uint32_t elapsed = now_ms - start_ms_;
  if (elapsed >= duration_ms_) return 0;
  return static_cast<uint8_t>((duration_ms_ - elapsed + 999) / 1000);
}

}  // namespace ob
