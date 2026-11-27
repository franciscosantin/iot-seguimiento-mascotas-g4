// Pruebas de la interfaz local (pantalla, LED, buzzer).
#include <string.h>
#include <unity.h>

#include "ble_sim.h"
#include "radio_sim.h"
#include "raw_frame.h"
#include "ui.h"
#include "unit.h"

using namespace ob;

void setUp(void) {}
void tearDown(void) {}

static UiInput base_input(uint32_t now_ms = 100000) {
  UiInput in;
  memset(&in, 0, sizeof(in));
  in.now_ms = now_ms;
  in.collar_online = true;
  in.has_data = true;
  in.data_age_s = 5;
  in.offline_timeout_s = 150;  // intervalo 60 s
  in.fix = 2;
  in.battery_pct = 85;
  in.rssi_dbm = -92;
  in.cmd.phase = CmdPhase::None;
  return in;
}

static bool line_is(const UiScreen& s, uint8_t row, const char* text) {
  char expect[kUiCols + 1];
  memset(expect, ' ', kUiCols);
  expect[kUiCols] = '\0';
  memcpy(expect, text, strlen(text));
  return memcmp(s.line[row], expect, kUiCols + 1) == 0;
}

// =====================================================================
// 1. Frescura de la posicion
// =====================================================================
static void test_freshness_scales_with_the_offline_timeout(void) {
  UiInput in = base_input();
  in.offline_timeout_s = 150;
  in.data_age_s = 74;  TEST_ASSERT_EQUAL_INT(Freshness::Fresh, ui_freshness(in));
  in.data_age_s = 75;  TEST_ASSERT_EQUAL_INT(Freshness::Aging, ui_freshness(in));
  in.data_age_s = 149; TEST_ASSERT_EQUAL_INT(Freshness::Aging, ui_freshness(in));
  in.data_age_s = 150; TEST_ASSERT_EQUAL_INT(Freshness::Stale, ui_freshness(in));
  // Un collar en ahorro (T_offline mayor) tolera mas antiguedad antes de "vieja".
  in.offline_timeout_s = 330;
  in.data_age_s = 160; TEST_ASSERT_EQUAL_INT(Freshness::Fresh, ui_freshness(in));
}

static void test_freshness_unknown_without_data(void) {
  UiInput in = base_input();
  in.has_data = false;
  TEST_ASSERT_EQUAL_INT(Freshness::Unknown, ui_freshness(in));
  in = base_input();
  in.data_age_s = kSecondsUnknown;
  TEST_ASSERT_EQUAL_INT(Freshness::Unknown, ui_freshness(in));
}

// =====================================================================
// 2. Texto
// =====================================================================
static void test_format_age(void) {
  char b[16];
  ui_format_age(0, b, sizeof(b));      TEST_ASSERT_EQUAL_INT(0, strcmp(b, "0 s"));
  ui_format_age(59, b, sizeof(b));     TEST_ASSERT_EQUAL_INT(0, strcmp(b, "59 s"));
  ui_format_age(60, b, sizeof(b));     TEST_ASSERT_EQUAL_INT(0, strcmp(b, "1 min"));
  ui_format_age(3599, b, sizeof(b));   TEST_ASSERT_EQUAL_INT(0, strcmp(b, "59 min"));
  ui_format_age(3600, b, sizeof(b));   TEST_ASSERT_EQUAL_INT(0, strcmp(b, "1 h"));
  ui_format_age(65535, b, sizeof(b));  TEST_ASSERT_EQUAL_INT(0, strcmp(b, "18 h"));
  ui_format_age(86400, b, sizeof(b));  TEST_ASSERT_EQUAL_INT(0, strcmp(b, ">1 d"));
  // buffer chico: no desborda y termina en '\0'
  char s[4];
  TEST_ASSERT_TRUE(ui_format_age(3600, s, sizeof(s)) < sizeof(s));
  TEST_ASSERT_EQUAL_UINT8(0, s[3]);
  TEST_ASSERT_EQUAL_UINT32(0, ui_format_age(5, nullptr, 0));
}

static void test_screen_online_fresh(void) {
  UiScreen s;
  ui_render(base_input(), &s);
  TEST_ASSERT_TRUE(line_is(s, 0, "COLLAR ONLINE"));
  TEST_ASSERT_TRUE(line_is(s, 1, "Pos: 5 s RECIENTE"));
  TEST_ASSERT_TRUE(line_is(s, 2, "GPS:3D Bat:85% -92dBm"));
  TEST_ASSERT_TRUE(line_is(s, 3, "Orden: -"));
  TEST_ASSERT_TRUE(line_is(s, 4, "App: sin conexion"));
}

static void test_screen_states_are_distinguishable(void) {
  UiScreen s;
  UiInput in = base_input();
  in.collar_online = false;  // tuvo datos y ya no llegan
  in.data_age_s = 200;
  ui_render(in, &s);
  TEST_ASSERT_TRUE(line_is(s, 0, "COLLAR OFFLINE"));
  TEST_ASSERT_TRUE(line_is(s, 1, "Pos: 3 min MUY VIEJA"));

  in = base_input();
  in.collar_online = false;
  in.has_data = false;
  in.data_age_s = kSecondsUnknown;
  ui_render(in, &s);
  TEST_ASSERT_TRUE(line_is(s, 0, "COLLAR SIN DATOS"));
  TEST_ASSERT_TRUE(line_is(s, 1, "Pos: sin datos"));
  TEST_ASSERT_TRUE(line_is(s, 2, "GPS:-- Bat:-- ---dBm"));

  in = base_input();
  in.fix = 0;
  in.battery_pct = 0xFF;
  ui_render(in, &s);
  TEST_ASSERT_TRUE(line_is(s, 2, "GPS:NO Bat:-- -92dBm"));
  in.fix = 1;
  ui_render(in, &s);
  TEST_ASSERT_TRUE(line_is(s, 2, "GPS:2D Bat:-- -92dBm"));
}

static void test_screen_command_phases(void) {
  UiScreen s;
  UiInput in = base_input(50000);
  in.cmd.phase = CmdPhase::Pending;
  in.cmd.opcode = kBleOpFindMe;
  ui_render(in, &s);
  TEST_ASSERT_TRUE(line_is(s, 3, "Buscar: enviando..."));

  in.cmd.phase = CmdPhase::Done;
  in.cmd.changed_ms = 49000;
  in.cmd.result = kBleResultOk;
  ui_render(in, &s);
  TEST_ASSERT_TRUE(line_is(s, 3, "Buscar: CONFIRMADA"));
  in.cmd.result = kBleResultNoResponse;
  ui_render(in, &s);
  TEST_ASSERT_TRUE(line_is(s, 3, "Buscar: SIN RESPUESTA"));
  in.cmd.result = kBleResultBusy;
  ui_render(in, &s);
  TEST_ASSERT_TRUE(line_is(s, 3, "Buscar: OCUPADA"));
  in.cmd.result = kBleResultUnsupported;
  in.cmd.opcode = kBleOpSetInterval;
  ui_render(in, &s);
  TEST_ASSERT_TRUE(line_is(s, 3, "Interv: RECHAZADA"));
  in.cmd.opcode = 77;  // opcode desconocido
  ui_render(in, &s);
  TEST_ASSERT_TRUE(line_is(s, 3, "Orden: RECHAZADA"));
  in.cmd.result = 9;   // resultado que no deberia existir
  ui_render(in, &s);
  TEST_ASSERT_TRUE(line_is(s, 3, "Orden: ERROR"));

  // Una orden terminada se borra a los 10 s; una pendiente nunca se oculta.
  in.cmd.opcode = kBleOpFindMe;
  in.cmd.result = kBleResultOk;
  in.now_ms = 49000 + kUiCommandResultShowMs - 1;
  ui_render(in, &s);
  TEST_ASSERT_TRUE(line_is(s, 3, "Buscar: CONFIRMADA"));
  in.now_ms = 49000 + kUiCommandResultShowMs;
  ui_render(in, &s);
  TEST_ASSERT_TRUE(line_is(s, 3, "Orden: -"));
  in.cmd.phase = CmdPhase::Pending;
  in.now_ms = 49000 + 1000000;
  ui_render(in, &s);
  TEST_ASSERT_TRUE(line_is(s, 3, "Buscar: enviando..."));
}

static void test_screen_survives_clock_wraparound(void) {
  UiScreen s;
  UiInput in = base_input(5);  // millis() acaba de dar la vuelta
  in.cmd.phase = CmdPhase::Done;
  in.cmd.opcode = kBleOpFindMe;
  in.cmd.result = kBleResultOk;
  in.cmd.changed_ms = 0xFFFFFFFFu - 1000;  // 1006 ms antes
  ui_render(in, &s);
  TEST_ASSERT_TRUE(line_is(s, 3, "Buscar: CONFIRMADA"));
}

static void test_every_line_is_exactly_21_columns_of_printable_ascii(void) {
  // Con entradas extremas ninguna fila desborda ni lleva basura.
  UiInput in = base_input();
  in.rssi_dbm = -128;
  in.data_age_s = 4000000000u;
  in.battery_pct = 200;
  in.cmd.phase = CmdPhase::Done;
  in.cmd.opcode = kBleOpSetInterval;
  in.cmd.result = kBleResultNoResponse;
  in.cmd.changed_ms = in.now_ms;
  in.ble_connected = true;
  UiScreen s;
  memset(&s, 0x7F, sizeof(s));
  ui_render(in, &s);
  for (uint8_t r = 0; r < kUiLines; ++r) {
    TEST_ASSERT_EQUAL_UINT32(kUiCols, strlen(s.line[r]));
    for (uint8_t c = 0; c < kUiCols; ++c) TEST_ASSERT_TRUE(s.line[r][c] >= 32 && s.line[r][c] < 127);
  }
  TEST_ASSERT_TRUE(line_is(s, 3, "Interv: SIN RESPUESTA"));  // el texto mas largo justo entra
  TEST_ASSERT_TRUE(line_is(s, 4, "App: conectada"));
}

// =====================================================================
// 3. LED
// =====================================================================
static void test_led_pattern_follows_collar_state(void) {
  UiInput in = base_input();
  TEST_ASSERT_EQUAL_INT(LedPattern::Solid, ui_led_pattern(in));      // online, reciente, con fix
  in.fix = 0;
  TEST_ASSERT_EQUAL_INT(LedPattern::SlowBlink, ui_led_pattern(in));  // sin fix
  in = base_input();
  in.data_age_s = 100;                                               // envejece
  TEST_ASSERT_EQUAL_INT(LedPattern::SlowBlink, ui_led_pattern(in));
  in = base_input();
  in.collar_online = false;
  TEST_ASSERT_EQUAL_INT(LedPattern::FastBlink, ui_led_pattern(in));
  in.has_data = false;
  TEST_ASSERT_EQUAL_INT(LedPattern::FastBlink, ui_led_pattern(in));
}

static void test_led_level_blink_rates(void) {
  TEST_ASSERT_TRUE(ui_led_level(LedPattern::Solid, 0));
  TEST_ASSERT_TRUE(ui_led_level(LedPattern::Solid, 123456));
  // 1 Hz: 500 ms encendido, 500 ms apagado
  TEST_ASSERT_TRUE(ui_led_level(LedPattern::SlowBlink, 0));
  TEST_ASSERT_TRUE(ui_led_level(LedPattern::SlowBlink, 499));
  TEST_ASSERT_FALSE(ui_led_level(LedPattern::SlowBlink, 500));
  TEST_ASSERT_TRUE(ui_led_level(LedPattern::SlowBlink, 1000));
  // 4 Hz
  TEST_ASSERT_TRUE(ui_led_level(LedPattern::FastBlink, 0));
  TEST_ASSERT_FALSE(ui_led_level(LedPattern::FastBlink, 125));
  TEST_ASSERT_TRUE(ui_led_level(LedPattern::FastBlink, 250));
}

// =====================================================================
// 4. Patrones de sonido
// =====================================================================
static void test_every_sound_pattern_is_finite_and_short(void) {
  const SoundEvent all[] = {SoundEvent::CommandOk, SoundEvent::CommandFailed,
                            SoundEvent::CollarOffline};
  for (size_t i = 0; i < sizeof(all) / sizeof(all[0]); ++i) {
    const SoundPattern p = ui_sound_pattern(all[i]);
    TEST_ASSERT_TRUE(p.steps >= 1 && p.steps <= kMaxSoundSteps);
    uint32_t total = 0;
    for (uint8_t k = 0; k < p.steps; ++k) {
      TEST_ASSERT_TRUE(p.step[k].on_ms > 0);
      total += p.step[k].on_ms + p.step[k].off_ms;
    }
    TEST_ASSERT_TRUE(total < kMaxSoundTotalMs);
  }
  TEST_ASSERT_EQUAL_UINT8(0, ui_sound_pattern(SoundEvent::None).steps);
}

// =====================================================================
// 5. Ui: pantalla, LED y sonido en conjunto
// =====================================================================
struct Rig {
  DisplaySim d;
  LedSim l;
  BuzzerSim b;
  Ui ui;
  explicit Rig(bool buzzer = true) : ui(&d, &l, &b, buzzer) {}
};

static void test_ui_draws_first_then_only_on_change_and_rate_limited(void) {
  Rig r;
  UiInput in = base_input(1000);
  r.ui.update(in);
  TEST_ASSERT_EQUAL_UINT32(1, r.d.draws);          // primer dibujo inmediato
  in.now_ms = 1100;
  r.ui.update(in);
  TEST_ASSERT_EQUAL_UINT32(1, r.d.draws);          // sin cambios: nada

  in.now_ms = 1200;
  in.data_age_s = 6;                               // el texto cambia...
  r.ui.update(in);
  TEST_ASSERT_EQUAL_UINT32(1, r.d.draws);          // ...pero faltan 500 ms desde el ultimo dibujo
  in.now_ms = 1000 + kUiMinRedrawMs;
  r.ui.update(in);
  TEST_ASSERT_EQUAL_UINT32(2, r.d.draws);
  TEST_ASSERT_TRUE(line_is(r.d.last, 1, "Pos: 6 s RECIENTE"));
}

static void test_ui_redraws_periodically_even_without_changes(void) {
  Rig r;
  UiInput in = base_input(0);
  r.ui.update(in);
  for (uint32_t t = 100; t < kUiForceRedrawMs; t += 100) {
    in.now_ms = t;
    r.ui.update(in);
  }
  TEST_ASSERT_EQUAL_UINT32(1, r.d.draws);
  in.now_ms = kUiForceRedrawMs;
  r.ui.update(in);
  TEST_ASSERT_EQUAL_UINT32(2, r.d.draws);          // se autorrepara si el display perdio el contenido
}

static void test_ui_redraw_count_is_bounded_in_a_busy_loop(void) {
  Rig r;
  UiInput in = base_input(0);
  for (uint32_t t = 0; t < 10000; ++t) {  // un loop() que gira cada 1 ms durante 10 s
    in.now_ms = t;
    in.data_age_s = t / 1000;
    r.ui.update(in);
  }
  TEST_ASSERT_TRUE(r.d.draws <= 10000 / kUiMinRedrawMs + 1);
}

static void test_ui_led_only_written_when_it_changes(void) {
  Rig r;
  UiInput in = base_input(0);
  in.fix = 0;  // SlowBlink: 1 Hz
  for (uint32_t t = 0; t < 4000; t += 10) {
    in.now_ms = t;
    r.ui.update(in);
  }
  // 4 s a 1 Hz = 8 cambios de nivel (+1 por la escritura inicial)
  TEST_ASSERT_TRUE(r.l.changes <= 9);
  TEST_ASSERT_TRUE(r.l.changes >= 7);
  TEST_ASSERT_EQUAL_UINT32(r.l.changes, r.l.writes);  // nunca se reescribe el mismo nivel
}

// avanza el reloj de a 10 ms y devuelve cuanto tiempo estuvo sonando
static uint32_t run_ms(Rig* r, UiInput* in, uint32_t ms) {
  uint32_t on = 0;
  for (uint32_t i = 0; i < ms; i += 10) {
    in->now_ms += 10;
    r->ui.update(*in);
    if (r->b.on) on += 10;
  }
  return on;
}

static void test_ui_beeps_once_when_a_command_is_confirmed(void) {
  Rig r;
  UiInput in = base_input(1000);
  in.cmd.phase = CmdPhase::Pending;
  in.cmd.opcode = kBleOpFindMe;
  r.ui.update(in);
  TEST_ASSERT_EQUAL_UINT32(0, r.b.rising_edges);   // enviar no suena

  in.cmd.phase = CmdPhase::Done;
  in.cmd.result = kBleResultOk;
  in.cmd.changed_ms = in.now_ms;
  run_ms(&r, &in, 1000);
  TEST_ASSERT_EQUAL_UINT32(1, r.b.rising_edges);
  TEST_ASSERT_FALSE(r.b.on);
  TEST_ASSERT_FALSE(r.ui.sounding());
  // pasan los segundos con la orden ya mostrada: no vuelve a sonar
  run_ms(&r, &in, 5000);
  TEST_ASSERT_EQUAL_UINT32(1, r.b.rising_edges);
}

static void test_ui_beeps_three_times_when_a_command_fails(void) {
  Rig r;
  UiInput in = base_input(1000);
  in.cmd.phase = CmdPhase::Pending;
  r.ui.update(in);
  in.cmd.phase = CmdPhase::Done;
  in.cmd.result = kBleResultNoResponse;
  in.cmd.changed_ms = in.now_ms;
  run_ms(&r, &in, 1000);
  TEST_ASSERT_EQUAL_UINT32(3, r.b.rising_edges);
  TEST_ASSERT_FALSE(r.b.on);
}

static void test_ui_two_consecutive_commands_each_beep(void) {
  Rig r;
  UiInput in = base_input(1000);
  in.cmd.phase = CmdPhase::Done;
  in.cmd.ble_cmd_id = 1;
  in.cmd.result = kBleResultOk;
  in.cmd.changed_ms = 1000;
  r.ui.update(in);                                  // ya estaba terminada al arrancar: sin sonido
  TEST_ASSERT_EQUAL_UINT32(0, r.b.rising_edges);
  in.cmd.ble_cmd_id = 2;                            // otra orden, mismo resultado
  in.cmd.changed_ms = 3000;
  in.now_ms = 3000;
  run_ms(&r, &in, 500);
  TEST_ASSERT_EQUAL_UINT32(1, r.b.rising_edges);
}

static void test_ui_beeps_when_collar_goes_offline_but_not_when_it_comes_back(void) {
  Rig r;
  UiInput in = base_input(1000);
  r.ui.update(in);
  in.collar_online = false;
  run_ms(&r, &in, 1000);
  TEST_ASSERT_EQUAL_UINT32(1, r.b.rising_edges);    // un pitido largo
  in.collar_online = true;
  run_ms(&r, &in, 1000);
  TEST_ASSERT_EQUAL_UINT32(1, r.b.rising_edges);    // volver online: en silencio (se ve en pantalla y LED)
  TEST_ASSERT_FALSE(r.b.on);
}

static void test_ui_flapping_link_beeps_at_most_once_per_minimum_gap(void) {
  Rig r;
  UiInput in = base_input(1000);
  r.ui.update(in);
  // el collar cae y vuelve cada 5 s durante un minuto: un solo pitido
  for (uint8_t i = 0; i < 6; ++i) {
    in.collar_online = false;
    run_ms(&r, &in, 2500);
    in.collar_online = true;
    run_ms(&r, &in, 2500);
  }
  TEST_ASSERT_EQUAL_UINT32(1, r.b.rising_edges);
  // pasado el tiempo minimo, vuelve a avisar
  run_ms(&r, &in, kOfflineSoundMinGapMs);
  in.collar_online = false;
  run_ms(&r, &in, 1000);
  TEST_ASSERT_EQUAL_UINT32(2, r.b.rising_edges);
}

static void test_ui_offline_gap_survives_clock_wraparound(void) {
  Rig r;
  UiInput in = base_input(0xFFFFFFFFu - 2000u);
  r.ui.update(in);
  in.collar_online = false;
  run_ms(&r, &in, 1000);
  TEST_ASSERT_EQUAL_UINT32(1, r.b.rising_edges);
  in.collar_online = true;
  run_ms(&r, &in, 100);
  in.collar_online = false;
  run_ms(&r, &in, 1000);                            // el reloj ya dio la vuelta: sigue siendo 1 s despues
  TEST_ASSERT_EQUAL_UINT32(1, r.b.rising_edges);
}

static void test_ui_first_input_is_silent(void) {
  Rig r;
  UiInput in = base_input(1000);
  in.collar_online = false;
  in.has_data = false;
  run_ms(&r, &in, 2000);
  TEST_ASSERT_EQUAL_UINT32(0, r.b.rising_edges);    // arrancar sin collar no hace ruido
}

static void test_ui_muted_buzzer_never_sounds_but_led_and_screen_work(void) {
  Rig r(false);
  UiInput in = base_input(1000);
  r.ui.update(in);
  in.collar_online = false;
  run_ms(&r, &in, 1000);
  TEST_ASSERT_EQUAL_UINT32(0, r.b.rising_edges);
  TEST_ASSERT_FALSE(r.b.on);
  TEST_ASSERT_TRUE(line_is(r.d.last, 0, "COLLAR OFFLINE"));
  TEST_ASSERT_TRUE(r.l.changes > 0);
}

static void test_ui_new_event_replaces_the_current_sound_and_buzzer_always_ends_off(void) {
  Rig r;
  UiInput in = base_input(1000);
  r.ui.update(in);
  // eventos en rafaga: apagado, encendido, apagado... cada 50 ms
  for (int i = 0; i < 40; ++i) {
    in.collar_online = !in.collar_online;
    in.now_ms += 50;
    r.ui.update(in);
  }
  // el estado final deja de cambiar: el buzzer debe terminar apagado
  run_ms(&r, &in, kMaxSoundTotalMs + 100);
  TEST_ASSERT_FALSE(r.b.on);
  TEST_ASSERT_FALSE(r.ui.sounding());
}

static void test_ui_sound_stops_by_hard_cap_even_if_the_clock_jumps(void) {
  Rig r;
  UiInput in = base_input(1000);
  r.ui.update(in);
  in.collar_online = false;
  in.now_ms += 10;
  r.ui.update(in);
  TEST_ASSERT_TRUE(r.b.on);
  in.now_ms += 100000;                              // el loop se quedo trabado 100 s
  r.ui.update(in);
  TEST_ASSERT_FALSE(r.b.on);
}

// =====================================================================
// 6. make_ui_input: lee la unidad real (con radio y BLE simulados)
// =====================================================================
static void test_make_ui_input_reads_the_real_unit(void) {
  RadioSim radio;
  BleSim ble;
  Unit unit(0x0401, &radio, &ble, 1);
  UiInput in = make_ui_input(unit, ble.connected(), 1000);
  TEST_ASSERT_FALSE(in.collar_online);
  TEST_ASSERT_FALSE(in.has_data);
  TEST_ASSERT_EQUAL_UINT8(0xFF, in.battery_pct);
  TEST_ASSERT_EQUAL_UINT32(kSecondsUnknown, in.data_age_s);

  uint8_t f[kMaxFrameLen];
  const size_t n = raw_telemetry(f, 0x0401, 1, 0x06, -34603722, -58381592, 85, 2, nullptr, 0);
  radio.feed(f, n);
  unit.tick(2000);
  in = make_ui_input(unit, ble.connected(), 7000);
  TEST_ASSERT_TRUE(in.collar_online);
  TEST_ASSERT_TRUE(in.has_data);
  TEST_ASSERT_EQUAL_UINT8(2, in.fix);
  TEST_ASSERT_EQUAL_UINT8(85, in.battery_pct);
  TEST_ASSERT_EQUAL_UINT32(5, in.data_age_s);
  TEST_ASSERT_EQUAL_UINT32(60, in.offline_timeout_s);
  UiScreen s;
  ui_render(in, &s);
  TEST_ASSERT_TRUE(line_is(s, 0, "COLLAR ONLINE"));
  TEST_ASSERT_TRUE(line_is(s, 1, "Pos: 5 s RECIENTE"));
}

static void test_ui_follows_a_find_me_end_to_end(void) {
  RadioSim radio;
  BleSim ble;
  Unit unit(0x0401, &radio, &ble, 1);
  DisplaySim d; LedSim l; BuzzerSim b;
  Ui ui(&d, &l, &b, true);

  uint8_t f[kMaxFrameLen];
  size_t n = raw_telemetry(f, 0x0401, 1, 0x06, -34603722, -58381592, 85, 2, nullptr, 0);
  radio.feed(f, n);
  ble.set_connected(true);
  uint32_t now = 1000;
  unit.tick(now);
  ui.update(make_ui_input(unit, true, now));
  TEST_ASSERT_TRUE(line_is(d.last, 0, "COLLAR ONLINE"));
  TEST_ASSERT_TRUE(line_is(d.last, 4, "App: conectada"));

  const uint8_t cmd[5] = {7, 0, kBleOpFindMe, 10, 0};  // find_me 10 s
  ble.write_command(cmd, sizeof(cmd));
  now += 600;
  unit.tick(now);
  ui.update(make_ui_input(unit, true, now));
  TEST_ASSERT_TRUE(line_is(d.last, 3, "Buscar: enviando..."));
  TEST_ASSERT_EQUAL_UINT32(0, b.rising_edges);     // todavia no hay confirmacion: no suena

  // el collar confirma de verdad
  uint8_t sent[kMaxFrameLen];
  size_t sl = 0;
  Frame cf;
  bool found = false;  // antes salio el REQUEST_TELEMETRY de la unidad: se busca el FIND_ME
  while (!found && radio.take_sent(sent, sizeof(sent), &sl)) {
    TEST_ASSERT_EQUAL_INT(DecodeStatus::Ok, decode_frame(sent, sl, 0x0401, &cf));
    found = cf.command.cmd_code == kCmdFindMe;
  }
  TEST_ASSERT_TRUE(found);
  uint8_t ack[kMaxFrameLen];
  const size_t an = encode_ack(0x0401, Ack{cf.command.cmd_id, cf.command.cmd_code, kAckOk}, ack, sizeof(ack));
  radio.feed(ack, an);
  for (int i = 0; i < 60; ++i) {                    // 600 ms de loop
    now += 10;
    unit.tick(now);
    ui.update(make_ui_input(unit, true, now));
  }
  TEST_ASSERT_TRUE(line_is(d.last, 3, "Buscar: CONFIRMADA"));
  TEST_ASSERT_EQUAL_UINT32(1, b.rising_edges);
  TEST_ASSERT_FALSE(b.on);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_freshness_scales_with_the_offline_timeout);
  RUN_TEST(test_freshness_unknown_without_data);
  RUN_TEST(test_format_age);
  RUN_TEST(test_screen_online_fresh);
  RUN_TEST(test_screen_states_are_distinguishable);
  RUN_TEST(test_screen_command_phases);
  RUN_TEST(test_screen_survives_clock_wraparound);
  RUN_TEST(test_every_line_is_exactly_21_columns_of_printable_ascii);
  RUN_TEST(test_led_pattern_follows_collar_state);
  RUN_TEST(test_led_level_blink_rates);
  RUN_TEST(test_every_sound_pattern_is_finite_and_short);
  RUN_TEST(test_ui_draws_first_then_only_on_change_and_rate_limited);
  RUN_TEST(test_ui_redraws_periodically_even_without_changes);
  RUN_TEST(test_ui_redraw_count_is_bounded_in_a_busy_loop);
  RUN_TEST(test_ui_led_only_written_when_it_changes);
  RUN_TEST(test_ui_beeps_once_when_a_command_is_confirmed);
  RUN_TEST(test_ui_beeps_three_times_when_a_command_fails);
  RUN_TEST(test_ui_two_consecutive_commands_each_beep);
  RUN_TEST(test_ui_beeps_when_collar_goes_offline_but_not_when_it_comes_back);
  RUN_TEST(test_ui_flapping_link_beeps_at_most_once_per_minimum_gap);
  RUN_TEST(test_ui_offline_gap_survives_clock_wraparound);
  RUN_TEST(test_ui_first_input_is_silent);
  RUN_TEST(test_ui_muted_buzzer_never_sounds_but_led_and_screen_work);
  RUN_TEST(test_ui_new_event_replaces_the_current_sound_and_buzzer_always_ends_off);
  RUN_TEST(test_ui_sound_stops_by_hard_cap_even_if_the_clock_jumps);
  RUN_TEST(test_make_ui_input_reads_the_real_unit);
  RUN_TEST(test_ui_follows_a_find_me_end_to_end);
  return UNITY_END();
}
