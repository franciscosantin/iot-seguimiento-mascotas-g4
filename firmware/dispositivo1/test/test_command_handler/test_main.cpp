// Comandos: cada fila del catalogo comun, parametros invalidos, codigo desconocido e
// idempotencia (una retransmision no se ejecuta dos veces y recibe el mismo ACK).
#include <string.h>
#include <unity.h>

#include "bytes.h"
#include "command_handler.h"

using namespace ob;

void setUp(void) {}
void tearDown(void) {}

static Command cmd(uint8_t id, uint8_t code, uint8_t plen = 0, uint8_t p0 = 0, uint8_t p1 = 0) {
  Command c;
  memset(&c, 0, sizeof(c));
  c.cmd_id = id;
  c.cmd_code = code;
  c.plen = plen;
  c.params[0] = p0;
  c.params[1] = p1;
  return c;
}

static Command set_interval(uint8_t id, uint16_t seconds) {
  Command c = cmd(id, kCmdSetInterval, 2);
  wr_be16(c.params, seconds);
  return c;
}

// ---- SET_INTERVAL ----
static void test_set_interval_accepts_the_valid_range(void) {
  FindMe fm;
  CommandHandler h(&fm, 10);
  TEST_ASSERT_EQUAL_UINT16(10, h.interval_s());

  CommandResult r = h.handle(set_interval(1, 5), 0);
  TEST_ASSERT_EQUAL_UINT8(kAckOk, r.ack.result);
  TEST_ASSERT_TRUE(r.interval_changed);
  TEST_ASSERT_EQUAL_UINT16(5, h.interval_s());

  r = h.handle(set_interval(2, 3600), 0);
  TEST_ASSERT_EQUAL_UINT8(kAckOk, r.ack.result);
  TEST_ASSERT_EQUAL_UINT16(3600, h.interval_s());
}

static void test_set_interval_rejects_out_of_range(void) {
  FindMe fm;
  CommandHandler h(&fm, 10);
  CommandResult r = h.handle(set_interval(1, 4), 0);
  TEST_ASSERT_EQUAL_UINT8(kAckInvalidParam, r.ack.result);
  TEST_ASSERT_FALSE(r.interval_changed);
  r = h.handle(set_interval(2, 3601), 0);
  TEST_ASSERT_EQUAL_UINT8(kAckInvalidParam, r.ack.result);
  TEST_ASSERT_EQUAL_UINT16(10, h.interval_s());
}

static void test_set_interval_rejects_wrong_plen(void) {
  FindMe fm;
  CommandHandler h(&fm, 10);
  const CommandResult r = h.handle(cmd(1, kCmdSetInterval, 1, 20), 0);
  TEST_ASSERT_EQUAL_UINT8(kAckInvalidParam, r.ack.result);
  TEST_ASSERT_EQUAL_UINT16(10, h.interval_s());
}

// ---- FIND_ME ----
static void test_find_me_starts_the_alert_and_acks_ok(void) {
  FindMe fm;
  CommandHandler h(&fm, 10);
  const CommandResult r = h.handle(cmd(2, kCmdFindMe, 1, 10), 1000);
  TEST_ASSERT_EQUAL_UINT8(kAckOk, r.ack.result);
  TEST_ASSERT_EQUAL_UINT8(2, r.ack.cmd_id);
  TEST_ASSERT_EQUAL_UINT8(kCmdFindMe, r.ack.cmd_code);
  TEST_ASSERT_TRUE(fm.active());
  TEST_ASSERT_EQUAL_UINT8(10, fm.remaining_s(1000));
}

static void test_find_me_zero_stops_the_alert(void) {
  FindMe fm;
  CommandHandler h(&fm, 10);
  h.handle(cmd(2, kCmdFindMe, 1, 30), 0);
  const CommandResult r = h.handle(cmd(3, kCmdFindMe, 1, 0), 1000);
  TEST_ASSERT_EQUAL_UINT8(kAckOk, r.ack.result);
  TEST_ASSERT_FALSE(fm.active());
}

static void test_find_me_over_60_is_invalid_and_does_not_sound(void) {
  FindMe fm;
  CommandHandler h(&fm, 10);
  const CommandResult r = h.handle(cmd(2, kCmdFindMe, 1, 61), 0);
  TEST_ASSERT_EQUAL_UINT8(kAckInvalidParam, r.ack.result);
  TEST_ASSERT_FALSE(fm.active());
}

static void test_find_me_rejects_wrong_plen(void) {
  FindMe fm;
  CommandHandler h(&fm, 10);
  TEST_ASSERT_EQUAL_UINT8(kAckInvalidParam, h.handle(cmd(2, kCmdFindMe, 0), 0).ack.result);
  TEST_ASSERT_EQUAL_UINT8(kAckInvalidParam, h.handle(cmd(3, kCmdFindMe, 2, 5, 5), 0).ack.result);
  TEST_ASSERT_FALSE(fm.active());
}

// ---- REQUEST_TELEMETRY y codigos desconocidos ----
static void test_request_telemetry(void) {
  FindMe fm;
  CommandHandler h(&fm, 10);
  const CommandResult r = h.handle(cmd(4, kCmdRequestTelemetry), 0);
  TEST_ASSERT_EQUAL_UINT8(kAckOk, r.ack.result);
  TEST_ASSERT_TRUE(r.telemetry_requested);
  TEST_ASSERT_EQUAL_UINT8(kAckInvalidParam, h.handle(cmd(5, kCmdRequestTelemetry, 1, 1), 0).ack.result);
}

static void test_unknown_and_other_group_commands_are_unsupported(void) {
  FindMe fm;
  CommandHandler h(&fm, 10);
  TEST_ASSERT_EQUAL_UINT8(kAckUnsupported, h.handle(cmd(1, 0x00), 0).ack.result);
  TEST_ASSERT_EQUAL_UINT8(kAckUnsupported, h.handle(cmd(2, 0x10, 1, 1), 0).ack.result);
  TEST_ASSERT_EQUAL_UINT8(kAckUnsupported, h.handle(cmd(3, 0x70, 2, 1, 2), 0).ack.result);
  TEST_ASSERT_FALSE(fm.active());
  TEST_ASSERT_EQUAL_UINT16(10, h.interval_s());
}

// ---- Idempotencia ----
static void test_retransmission_is_not_executed_again(void) {
  FindMe fm;
  CommandHandler h(&fm, 10);
  h.handle(cmd(7, kCmdFindMe, 1, 10), 0);

  const CommandResult r = h.handle(cmd(7, kCmdFindMe, 1, 10), 3000);
  TEST_ASSERT_TRUE(r.repeated);
  TEST_ASSERT_EQUAL_UINT8(kAckOk, r.ack.result);
  TEST_ASSERT_EQUAL_UINT8(7, r.ack.cmd_id);
  TEST_ASSERT_EQUAL_UINT8(7, fm.remaining_s(3000));  // el aviso no volvio a empezar
}

static void test_retransmission_of_a_rejected_command_repeats_the_error(void) {
  FindMe fm;
  CommandHandler h(&fm, 10);
  h.handle(cmd(8, kCmdFindMe, 1, 61), 0);
  const CommandResult r = h.handle(cmd(8, kCmdFindMe, 1, 61), 1000);
  TEST_ASSERT_TRUE(r.repeated);
  TEST_ASSERT_EQUAL_UINT8(kAckInvalidParam, r.ack.result);
}

static void test_repeated_request_does_not_ask_for_telemetry_again(void) {
  FindMe fm;
  CommandHandler h(&fm, 10);
  h.handle(cmd(4, kCmdRequestTelemetry), 0);
  const CommandResult r = h.handle(cmd(4, kCmdRequestTelemetry), 1000);
  TEST_ASSERT_TRUE(r.repeated);
  TEST_ASSERT_FALSE(r.telemetry_requested);
}

static void test_same_id_with_other_content_is_a_new_command(void) {
  FindMe fm;
  CommandHandler h(&fm, 10);
  h.handle(cmd(7, kCmdFindMe, 1, 10), 0);
  CommandResult r = h.handle(cmd(7, kCmdFindMe, 1, 20), 1000);
  TEST_ASSERT_FALSE(r.repeated);
  TEST_ASSERT_EQUAL_UINT8(20, fm.remaining_s(1000));
  r = h.handle(set_interval(7, 30), 2000);
  TEST_ASSERT_FALSE(r.repeated);
  TEST_ASSERT_EQUAL_UINT16(30, h.interval_s());
}

static void test_same_command_after_the_window_runs_again(void) {
  // Una unidad que se reinicio puede repetir un CMD_ID viejo: el aviso tiene que sonar.
  FindMe fm;
  CommandHandler h(&fm, 10);
  h.handle(cmd(7, kCmdFindMe, 1, 5), 0);
  fm.update(5000);
  TEST_ASSERT_FALSE(fm.active());
  const CommandResult r = h.handle(cmd(7, kCmdFindMe, 1, 5), kRepeatWindowMs);
  TEST_ASSERT_FALSE(r.repeated);
  TEST_ASSERT_TRUE(fm.active());
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_set_interval_accepts_the_valid_range);
  RUN_TEST(test_set_interval_rejects_out_of_range);
  RUN_TEST(test_set_interval_rejects_wrong_plen);
  RUN_TEST(test_find_me_starts_the_alert_and_acks_ok);
  RUN_TEST(test_find_me_zero_stops_the_alert);
  RUN_TEST(test_find_me_over_60_is_invalid_and_does_not_sound);
  RUN_TEST(test_find_me_rejects_wrong_plen);
  RUN_TEST(test_request_telemetry);
  RUN_TEST(test_unknown_and_other_group_commands_are_unsupported);
  RUN_TEST(test_retransmission_is_not_executed_again);
  RUN_TEST(test_retransmission_of_a_rejected_command_repeats_the_error);
  RUN_TEST(test_repeated_request_does_not_ask_for_telemetry_again);
  RUN_TEST(test_same_id_with_other_content_is_a_new_command);
  RUN_TEST(test_same_command_after_the_window_runs_again);
  return UNITY_END();
}
