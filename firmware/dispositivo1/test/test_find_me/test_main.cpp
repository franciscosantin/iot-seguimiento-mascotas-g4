// Aviso sonoro: arranque, vencimiento local, apagado, actualizacion del tiempo, tope de 60 s
// y funcionamiento cuando millis() da la vuelta.
#include <unity.h>

#include "find_me.h"

using namespace ob;

void setUp(void) {}
void tearDown(void) {}

static void test_starts_off(void) {
  FindMe f;
  TEST_ASSERT_FALSE(f.active());
  TEST_ASSERT_FALSE(f.output_on(0));
  TEST_ASSERT_EQUAL_UINT8(0, f.remaining_s(0));
}

static void test_turns_itself_off_after_n_seconds(void) {
  FindMe f;
  f.start(10, 1000);
  f.update(1000);
  TEST_ASSERT_TRUE(f.active());
  TEST_ASSERT_EQUAL_UINT8(10, f.remaining_s(1000));
  f.update(10999);
  TEST_ASSERT_TRUE(f.active());
  f.update(11000);
  TEST_ASSERT_FALSE(f.active());
  TEST_ASSERT_FALSE(f.output_on(11000));
}

static void test_output_is_off_at_expiry_even_without_update(void) {
  FindMe f;
  f.start(1, 0);
  TEST_ASSERT_TRUE(f.output_on(0));
  TEST_ASSERT_FALSE(f.output_on(1000));
}

static void test_zero_stops_it(void) {
  FindMe f;
  f.start(30, 0);
  f.start(0, 500);
  TEST_ASSERT_FALSE(f.active());
  TEST_ASSERT_FALSE(f.output_on(500));
}

static void test_new_command_replaces_remaining_time(void) {
  FindMe f;
  f.start(60, 0);
  f.start(5, 20000);
  TEST_ASSERT_EQUAL_UINT8(5, f.remaining_s(20000));
  f.update(25000);
  TEST_ASSERT_FALSE(f.active());
}

static void test_never_longer_than_60_seconds(void) {
  FindMe f;
  f.start(200, 0);
  TEST_ASSERT_EQUAL_UINT8(60, f.remaining_s(0));
  f.update(60000);
  TEST_ASSERT_FALSE(f.active());
}

static void test_beep_pattern(void) {
  FindMe f;
  f.start(10, 0);
  TEST_ASSERT_TRUE(f.output_on(0));
  TEST_ASSERT_TRUE(f.output_on(199));
  TEST_ASSERT_FALSE(f.output_on(200));
  TEST_ASSERT_FALSE(f.output_on(399));
  TEST_ASSERT_TRUE(f.output_on(400));
}

static void test_works_across_millis_wraparound(void) {
  FindMe f;
  const uint32_t start = 0xFFFFFFFFu - 2000;
  f.start(10, start);
  f.update(start + 5000);  // ya paso por cero
  TEST_ASSERT_TRUE(f.active());
  TEST_ASSERT_EQUAL_UINT8(5, f.remaining_s(start + 5000));
  f.update(start + 10000);
  TEST_ASSERT_FALSE(f.active());
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_starts_off);
  RUN_TEST(test_turns_itself_off_after_n_seconds);
  RUN_TEST(test_output_is_off_at_expiry_even_without_update);
  RUN_TEST(test_zero_stops_it);
  RUN_TEST(test_new_command_replaces_remaining_time);
  RUN_TEST(test_never_longer_than_60_seconds);
  RUN_TEST(test_beep_pattern);
  RUN_TEST(test_works_across_millis_wraparound);
  return UNITY_END();
}
