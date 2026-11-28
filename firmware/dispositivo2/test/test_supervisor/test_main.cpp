// Pruebas del Supervisor (watchdog, radio, memoria, loop lento) y del registro de arranques.
#include <string.h>
#include <unity.h>

#include "boot_record.h"
#include "radio_sim.h"
#include "supervisor.h"
#include "system.h"

using namespace ob;

void setUp(void) {}
void tearDown(void) {}

static UnitStats stats(uint32_t ok = 0, uint32_t failed = 0, uint32_t streak = 0) {
  UnitStats u;
  memset(&u, 0, sizeof(u));
  u.radio_tx_ok = ok;
  u.radio_tx_failed = failed;
  u.radio_tx_fail_streak = streak;
  return u;
}

struct Rig {
  SystemSim sys;
  RadioSim radio;
  Supervisor sup;
  explicit Rig(bool degraded = false) : sup(&sys, &radio, degraded) {}
  // avanza el reloj `ms` de a `step`
  void run(uint32_t* now, uint32_t ms, const UnitStats& u, uint32_t step = 20) {
    for (uint32_t t = 0; t < ms; t += step) { *now += step; sup.tick(*now, u); }
  }
};

// =====================================================================
// 1. Watchdog y latido
// =====================================================================
static void test_feeds_the_watchdog_every_tick(void) {
  Rig r;
  uint32_t now = 1000;
  r.run(&now, 1000, stats());
  TEST_ASSERT_EQUAL_UINT32(50, r.sys.feeds);
}

static void test_stops_feeding_once_a_restart_was_requested(void) {
  Rig r;
  r.sys.heap = 1000;                                   // memoria baja
  uint32_t now = 0;
  r.run(&now, 5 * kCheckIntervalMs, stats());
  TEST_ASSERT_EQUAL_UINT32(1, r.sys.restarts);
  const uint32_t feeds = r.sys.feeds;
  r.run(&now, 1000, stats());
  TEST_ASSERT_EQUAL_UINT32(feeds, r.sys.feeds);        // si el reinicio no ocurre, el watchdog de hardware lo fuerza
}

static void test_heartbeat_at_start_and_every_check(void) {
  Rig r;
  uint32_t now = 5000;
  r.sup.tick(now, stats());
  TEST_ASSERT_EQUAL_UINT32(1, r.sys.heartbeats);       // queda registrado desde el primer tick
  TEST_ASSERT_EQUAL_UINT32(5, r.sys.last_heartbeat_s);
  r.run(&now, 3 * kCheckIntervalMs, stats());
  TEST_ASSERT_EQUAL_UINT32(4, r.sys.heartbeats);
}

// =====================================================================
// 2. Loop lento
// =====================================================================
static void test_slow_loops_are_counted(void) {
  Rig r;
  r.sup.tick(1000, stats());
  r.sup.tick(1020, stats());                           // normal
  r.sup.tick(1020 + kSlowLoopMs, stats());             // justo en el limite: no es lento
  r.sup.tick(1020 + kSlowLoopMs + kSlowLoopMs + 1, stats());  // lento
  TEST_ASSERT_EQUAL_UINT32(1, r.sup.stats().slow_loops);
  TEST_ASSERT_EQUAL_UINT32(kSlowLoopMs + 1, r.sup.stats().max_loop_ms);
}

static void test_loop_gap_survives_clock_wraparound(void) {
  Rig r;
  r.sup.tick(0xFFFFFFF0u, stats());
  r.sup.tick(0x00000010u, stats());                    // 32 ms despues de dar la vuelta
  TEST_ASSERT_EQUAL_UINT32(0, r.sup.stats().slow_loops);
  TEST_ASSERT_EQUAL_UINT32(32, r.sup.stats().max_loop_ms);
}

// =====================================================================
// 3. Memoria
// =====================================================================
static void test_low_heap_restarts_only_after_several_checks(void) {
  Rig r;
  uint32_t now = 0;
  r.sys.heap = kMinFreeHeapBytes - 1;
  r.run(&now, kCheckIntervalMs * 2 + 100, stats());    // 2 revisiones
  TEST_ASSERT_EQUAL_UINT32(0, r.sys.restarts);
  r.run(&now, kCheckIntervalMs, stats());              // la tercera
  TEST_ASSERT_EQUAL_UINT32(1, r.sys.restarts);
  TEST_ASSERT_EQUAL_INT(RestartReason::LowHeap, r.sys.last_reason);
}

static void test_a_heap_dip_that_recovers_does_not_restart(void) {
  Rig r;
  uint32_t now = 0;
  for (int i = 0; i < 20; ++i) {
    r.sys.heap = (i % 3 == 2) ? 100000 : kMinFreeHeapBytes - 1;  // nunca 3 seguidas
    r.run(&now, kCheckIntervalMs, stats());
  }
  TEST_ASSERT_EQUAL_UINT32(0, r.sys.restarts);
}

static void test_min_free_heap_is_tracked(void) {
  Rig r;
  uint32_t now = 0;
  r.sys.heap = 90000; r.run(&now, kCheckIntervalMs, stats());
  r.sys.heap = 60000; r.run(&now, kCheckIntervalMs, stats());
  r.sys.heap = 80000; r.run(&now, kCheckIntervalMs, stats());
  TEST_ASSERT_EQUAL_UINT32(60000, r.sup.stats().min_free_heap);
}

// =====================================================================
// 4. Radio
// =====================================================================
static void test_radio_recovers_after_consecutive_send_failures(void) {
  Rig r;
  uint32_t now = 1000;
  r.radio.set_send_fails(true);
  r.run(&now, 200, stats(0, 2, 2));                    // 2 fallas: todavia no
  TEST_ASSERT_EQUAL_UINT32(0, r.radio.recover_calls());
  r.run(&now, 200, stats(0, 3, 3));                    // 3 seguidas: se reinicializa
  TEST_ASSERT_EQUAL_UINT32(1, r.radio.recover_calls());
  TEST_ASSERT_EQUAL_UINT32(1, r.sup.stats().radio_recoveries);
  TEST_ASSERT_EQUAL_UINT32(0, r.sys.restarts);
}

static void test_old_failure_streak_does_not_retrigger_without_new_failures(void) {
  Rig r;
  uint32_t now = 1000;
  r.run(&now, 100, stats(0, 3, 3));
  TEST_ASSERT_EQUAL_UINT32(1, r.radio.recover_calls());
  // La racha sigue en 3 porque nadie volvio a transmitir: no hay motivo para insistir.
  r.run(&now, 60000, stats(0, 3, 3));
  TEST_ASSERT_EQUAL_UINT32(1, r.radio.recover_calls());
  TEST_ASSERT_EQUAL_UINT32(0, r.sys.restarts);
}

static void test_dead_radio_restarts_after_max_attempts_with_backoff(void) {
  Rig r;
  r.radio.set_recover_succeeds(false);
  uint32_t now = 1000;
  uint32_t failed = 3;
  r.run(&now, 100, stats(0, failed, failed));          // intento 1
  TEST_ASSERT_EQUAL_UINT32(1, r.radio.recover_calls());
  // 3 fallas nuevas pero antes de la pausa: no insiste todavia
  failed += 3;
  r.run(&now, kRecoverBackoffMs - 1000, stats(0, failed, failed));
  TEST_ASSERT_EQUAL_UINT32(1, r.radio.recover_calls());
  r.run(&now, 2000, stats(0, failed, failed));         // pasada la pausa: intento 2
  TEST_ASSERT_EQUAL_UINT32(2, r.radio.recover_calls());
  failed += 3;
  r.run(&now, kRecoverBackoffMs + 100, stats(0, failed, failed));  // intento 3
  TEST_ASSERT_EQUAL_UINT32(3, r.radio.recover_calls());
  TEST_ASSERT_EQUAL_UINT32(0, r.sys.restarts);
  failed += 3;
  r.run(&now, kRecoverBackoffMs + 100, stats(0, failed, failed));  // ya no quedan intentos
  TEST_ASSERT_EQUAL_UINT32(3, r.radio.recover_calls());
  TEST_ASSERT_EQUAL_UINT32(1, r.sys.restarts);
  TEST_ASSERT_EQUAL_INT(RestartReason::RadioDead, r.sys.last_reason);
  TEST_ASSERT_EQUAL_UINT32(3, r.sup.stats().radio_recover_failed);
}

static void test_a_good_send_after_recovery_resets_the_attempts(void) {
  Rig r;
  r.radio.set_recover_succeeds(false);
  uint32_t now = 1000;
  uint32_t failed = 3;
  r.run(&now, 100, stats(0, failed, failed));                      // intento 1
  failed += 3;
  r.run(&now, kRecoverBackoffMs + 100, stats(0, failed, failed));  // intento 2
  // la radio se arregla: un envio bueno
  r.run(&now, 100, stats(1, failed, 0));
  // mucho despues vuelve a fallar: empieza de cero (no hay reinicio por acumulacion)
  for (int i = 0; i < 3; ++i) {
    failed += 3;
    r.run(&now, kRecoverBackoffMs + 100, stats(1, failed, failed));
  }
  TEST_ASSERT_EQUAL_UINT32(0, r.sys.restarts);
}

static void test_failed_self_check_triggers_recovery_at_the_periodic_check(void) {
  Rig r;
  uint32_t now = 0;
  r.radio.set_healthy(false);                          // el modulo no contesta
  r.run(&now, kCheckIntervalMs - 100, stats());
  TEST_ASSERT_EQUAL_UINT32(0, r.radio.recover_calls()); // todavia no se reviso
  r.run(&now, 200, stats());
  TEST_ASSERT_EQUAL_UINT32(1, r.radio.recover_calls());
  TEST_ASSERT_TRUE(r.radio.healthy());                 // RadioSim vuelve a estar sano al recuperarse
  r.run(&now, 5 * kCheckIntervalMs, stats());
  TEST_ASSERT_EQUAL_UINT32(1, r.radio.recover_calls()); // no insiste una vez sana
  TEST_ASSERT_EQUAL_UINT32(0, r.sys.restarts);
}

static void test_separate_recovered_episodes_never_add_up_to_a_restart(void) {
  Rig r;
  uint32_t now = 0;
  for (int episode = 0; episode < 6; ++episode) {      // la radio se cuelga y se recupera, una y otra vez
    r.radio.set_healthy(false);
    r.run(&now, kCheckIntervalMs, stats());            // se detecta y se recupera
    r.run(&now, 2 * kCheckIntervalMs, stats());        // varias revisiones sana
  }
  TEST_ASSERT_EQUAL_UINT32(6, r.radio.recover_calls());
  TEST_ASSERT_EQUAL_UINT32(0, r.sys.restarts);
}

static void test_permanently_unhealthy_radio_ends_in_a_restart(void) {
  Rig r;
  uint32_t now = 0;
  r.radio.set_healthy(false);
  r.radio.set_recover_succeeds(false);                 // y no se arregla
  r.run(&now, 10 * kCheckIntervalMs, stats());
  TEST_ASSERT_EQUAL_UINT32(kMaxRecoverAttempts, r.radio.recover_calls());
  TEST_ASSERT_EQUAL_UINT32(1, r.sys.restarts);
  TEST_ASSERT_EQUAL_INT(RestartReason::RadioDead, r.sys.last_reason);
}

// =====================================================================
// 5. Modo degradado: nunca un bucle de reinicios
// =====================================================================
static void test_degraded_mode_counts_but_never_restarts(void) {
  Rig r(true);
  uint32_t now = 0;
  r.sys.heap = 1000;
  r.radio.set_healthy(false);
  r.radio.set_recover_succeeds(false);
  r.run(&now, 10 * kCheckIntervalMs, stats());
  TEST_ASSERT_EQUAL_UINT32(0, r.sys.restarts);
  TEST_ASSERT_TRUE(r.sup.stats().restarts_suppressed >= 1);
  TEST_ASSERT_TRUE(r.sup.degraded());
  TEST_ASSERT_TRUE(r.sys.feeds > 0);                   // sigue alimentando el watchdog: la unidad sigue viva
}

// =====================================================================
// 6. Registro de arranques
// =====================================================================
static BootRecord rec(uint8_t rapid, uint32_t uptime_s, uint8_t reason = 0) {
  BootRecord r;
  memset(&r, 0, sizeof(r));
  r.magic = kBootMagic;
  r.rapid_restarts = rapid;
  r.last_uptime_s = uptime_s;
  r.last_reason = reason;
  return r;
}

static void test_boot_power_on_starts_fresh_even_with_a_valid_record(void) {
  const BootRecord b = boot_update(rec(2, 5, 1), ResetCause::PowerOn);
  TEST_ASSERT_EQUAL_UINT8(0, b.rapid_restarts);
  TEST_ASSERT_EQUAL_UINT8(0, b.last_reason);
  TEST_ASSERT_EQUAL_UINT32(kBootMagic, b.magic);
}

static void test_boot_garbage_memory_starts_fresh(void) {
  BootRecord g = rec(200, 3);
  g.magic = 0xDEADBEEFu;                               // memoria sin inicializar
  const BootRecord b = boot_update(g, ResetCause::Watchdog);
  TEST_ASSERT_EQUAL_UINT8(0, b.rapid_restarts);
}

static void test_boot_counts_rapid_restarts_and_cuts_the_streak(void) {
  BootRecord b = boot_update(rec(0, 10), ResetCause::Watchdog);    // la corrida duro 10 s
  TEST_ASSERT_EQUAL_UINT8(1, b.rapid_restarts);
  b.last_uptime_s = 30;
  b = boot_update(b, ResetCause::Panic);
  TEST_ASSERT_EQUAL_UINT8(2, b.rapid_restarts);
  b.last_uptime_s = kRapidRestartUptimeS - 1;
  b = boot_update(b, ResetCause::Software);
  TEST_ASSERT_EQUAL_UINT8(3, b.rapid_restarts);
  TEST_ASSERT_TRUE(boot_is_degraded(b));
  b.last_uptime_s = kRapidRestartUptimeS;                          // una corrida que duro lo suficiente
  b = boot_update(b, ResetCause::Watchdog);
  TEST_ASSERT_EQUAL_UINT8(0, b.rapid_restarts);                    // la racha se corta
  TEST_ASSERT_FALSE(boot_is_degraded(b));
}

static void test_reset_cause_names_are_never_empty(void) {
  const ResetCause all[] = {ResetCause::PowerOn, ResetCause::Software, ResetCause::Watchdog,
                            ResetCause::Panic, ResetCause::Brownout, ResetCause::Other};
  for (size_t i = 0; i < sizeof(all) / sizeof(all[0]); ++i) TEST_ASSERT_TRUE(strlen(reset_cause_name(all[i])) > 3);
}

static void test_boot_counter_saturates(void) {
  const BootRecord b = boot_update(rec(255, 1), ResetCause::Panic);
  TEST_ASSERT_EQUAL_UINT8(255, b.rapid_restarts);
}

static void test_boot_keeps_the_last_restart_reason_for_diagnosis(void) {
  const BootRecord b = boot_update(rec(0, 500, static_cast<uint8_t>(RestartReason::LowHeap)), ResetCause::Software);
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RestartReason::LowHeap), b.last_reason);
}

static void test_boot_loop_end_to_end_enters_degraded_mode(void) {
  // Una unidad que se cuelga a los 20 s cada vez: al 3er reinicio rapido queda degradada.
  BootRecord b = boot_update(rec(0, 0), ResetCause::PowerOn);
  for (int i = 0; i < 3; ++i) {
    b.last_uptime_s = 20;
    b = boot_update(b, ResetCause::Watchdog);
  }
  Rig r(boot_is_degraded(b));
  uint32_t now = 0;
  r.sys.heap = 100;
  r.run(&now, 6 * kCheckIntervalMs, stats());
  TEST_ASSERT_EQUAL_UINT32(0, r.sys.restarts);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_feeds_the_watchdog_every_tick);
  RUN_TEST(test_stops_feeding_once_a_restart_was_requested);
  RUN_TEST(test_heartbeat_at_start_and_every_check);
  RUN_TEST(test_slow_loops_are_counted);
  RUN_TEST(test_loop_gap_survives_clock_wraparound);
  RUN_TEST(test_low_heap_restarts_only_after_several_checks);
  RUN_TEST(test_a_heap_dip_that_recovers_does_not_restart);
  RUN_TEST(test_min_free_heap_is_tracked);
  RUN_TEST(test_radio_recovers_after_consecutive_send_failures);
  RUN_TEST(test_old_failure_streak_does_not_retrigger_without_new_failures);
  RUN_TEST(test_dead_radio_restarts_after_max_attempts_with_backoff);
  RUN_TEST(test_a_good_send_after_recovery_resets_the_attempts);
  RUN_TEST(test_failed_self_check_triggers_recovery_at_the_periodic_check);
  RUN_TEST(test_separate_recovered_episodes_never_add_up_to_a_restart);
  RUN_TEST(test_permanently_unhealthy_radio_ends_in_a_restart);
  RUN_TEST(test_degraded_mode_counts_but_never_restarts);
  RUN_TEST(test_boot_power_on_starts_fresh_even_with_a_valid_record);
  RUN_TEST(test_boot_garbage_memory_starts_fresh);
  RUN_TEST(test_boot_counts_rapid_restarts_and_cuts_the_streak);
  RUN_TEST(test_reset_cause_names_are_never_empty);
  RUN_TEST(test_boot_counter_saturates);
  RUN_TEST(test_boot_keeps_the_last_restart_reason_for_diagnosis);
  RUN_TEST(test_boot_loop_end_to_end_enters_degraded_mode);
  return UNITY_END();
}
