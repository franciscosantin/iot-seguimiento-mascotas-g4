#include "ui.h"

#include <string.h>

#include "unit.h"

namespace ob {

Ui::Ui(IDisplay* display, ILed* led, IBuzzer* buzzer, bool buzzer_enabled)
    : display_(display), led_(led), buzzer_(buzzer), buzzer_enabled_(buzzer_enabled) {
  memset(&screen_, 0, sizeof(screen_));
  memset(&drawn_screen_, 0, sizeof(drawn_screen_));
  drawn_ = false;
  last_draw_ms_ = 0;
  led_known_ = false;
  led_level_ = false;
  seen_input_ = false;
  prev_online_ = false;
  offline_sound_given_ = false;
  last_offline_sound_ms_ = 0;
  prev_phase_ = CmdPhase::None;
  prev_cmd_changed_ms_ = 0;
  prev_cmd_id_ = 0;
  playing_ = false;
  memset(&pattern_, 0, sizeof(pattern_));
  step_ = 0;
  step_on_ = false;
  step_start_ms_ = 0;
  sound_start_ms_ = 0;
  memset(&stats_, 0, sizeof(stats_));
}

void Ui::update(const UiInput& in) {
  detect_events(in);
  play(in.now_ms);
  update_led(in);
  update_display(in);
}

// ---- eventos -> sonido ----
void Ui::detect_events(const UiInput& in) {
  if (seen_input_) {
    if (prev_online_ && !in.collar_online) {
      // Un enlace que flapea no debe pitar cada vez: se avisa a lo sumo una vez por kOfflineSoundMinGapMs.
      if (!offline_sound_given_ || in.now_ms - last_offline_sound_ms_ >= kOfflineSoundMinGapMs) {
        offline_sound_given_ = true;
        last_offline_sound_ms_ = in.now_ms;
        start_sound(SoundEvent::CollarOffline, in.now_ms);
      }
    }

    const LastCommand& c = in.cmd;
    const bool just_done = c.phase == CmdPhase::Done &&
                           (prev_phase_ != CmdPhase::Done || c.changed_ms != prev_cmd_changed_ms_ ||
                            c.ble_cmd_id != prev_cmd_id_);
    if (just_done) {
      start_sound(c.result == kBleResultOk ? SoundEvent::CommandOk : SoundEvent::CommandFailed,
                  in.now_ms);
    }
  }
  seen_input_ = true;
  prev_online_ = in.collar_online;
  prev_phase_ = in.cmd.phase;
  prev_cmd_changed_ms_ = in.cmd.changed_ms;
  prev_cmd_id_ = in.cmd.ble_cmd_id;
}

void Ui::start_sound(SoundEvent e, uint32_t now_ms) {
  if (!buzzer_enabled_) return;
  const SoundPattern p = ui_sound_pattern(e);
  if (p.steps == 0) return;
  pattern_ = p;
  playing_ = true;
  step_ = 0;
  step_on_ = true;
  step_start_ms_ = now_ms;
  sound_start_ms_ = now_ms;
  buzzer_->set(true);
  ++stats_.sounds_started;
}

void Ui::stop_sound() {
  playing_ = false;
  step_on_ = false;
  buzzer_->set(false);
}

void Ui::play(uint32_t now_ms) {
  if (!playing_) return;
  // Tope duro: pase lo que pase (patron corrupto, reloj raro) el buzzer se apaga.
  if (now_ms - sound_start_ms_ >= kMaxSoundTotalMs || step_ >= pattern_.steps) {
    stop_sound();
    return;
  }
  const SoundStep& s = pattern_.step[step_];
  const uint32_t elapsed = now_ms - step_start_ms_;
  if (step_on_) {
    if (elapsed >= s.on_ms) {
      step_on_ = false;
      step_start_ms_ = now_ms;
      buzzer_->set(false);
      if (s.off_ms == 0) {  // ultimo paso sin pausa: se termina
        ++step_;
        if (step_ >= pattern_.steps) stop_sound();
        else { step_on_ = true; buzzer_->set(true); }
      }
    }
  } else if (elapsed >= s.off_ms) {
    ++step_;
    if (step_ >= pattern_.steps) { stop_sound(); return; }
    step_on_ = true;
    step_start_ms_ = now_ms;
    buzzer_->set(true);
  }
}

// ---- LED ----
void Ui::update_led(const UiInput& in) {
  const bool level = ui_led_level(ui_led_pattern(in), in.now_ms);
  if (!led_known_ || level != led_level_) {  // solo se escribe el pin si cambio
    led_->set(level);
    led_level_ = level;
    led_known_ = true;
  }
}

// ---- pantalla ----
void Ui::update_display(const UiInput& in) {
  if (drawn_ && (in.now_ms - last_draw_ms_) < kUiMinRedrawMs) return;  // no mas de ~2 por segundo
  ui_render(in, &screen_);
  const bool changed = !drawn_ || screen_ != drawn_screen_;
  const bool refresh_due = drawn_ && (in.now_ms - last_draw_ms_) >= kUiForceRedrawMs;
  if (!changed && !refresh_due) return;
  display_->draw(screen_);
  drawn_screen_ = screen_;
  drawn_ = true;
  last_draw_ms_ = in.now_ms;
  ++stats_.redraws;
}

// ---- Unit -> UiInput ----
UiInput make_ui_input(const Unit& unit, bool ble_connected, uint32_t now_ms) {
  const CollarLink& l = unit.link();
  UiInput in;
  in.now_ms = now_ms;
  in.ble_connected = ble_connected;
  in.collar_online = l.online();
  in.has_data = l.has_data();
  in.data_age_s = l.seconds_since_data(now_ms);
  in.offline_timeout_s = l.offline_timeout_s();
  in.fix = l.has_data() ? l.last().fix() : 0;
  in.battery_pct = l.has_data() ? l.last().battery_pct : 0xFF;
  in.rssi_dbm = l.rssi_dbm();
  in.cmd = unit.bridge().last();
  return in;
}

}  // namespace ob
