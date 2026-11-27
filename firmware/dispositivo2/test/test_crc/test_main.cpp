#include <unity.h>

#include "crc16.h"

void setUp(void) {}
void tearDown(void) {}

// Vector canonico de CRC-16/CCITT-FALSE
static void test_crc_check_string(void) {
  const uint8_t data[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  TEST_ASSERT_EQUAL_HEX16(0x29B1, ob::crc16_ccitt_false(data, sizeof(data)));
}

static void test_crc_empty_is_init_value(void) {
  TEST_ASSERT_EQUAL_HEX16(0xFFFF, ob::crc16_ccitt_false(nullptr, 0));
}

static void test_crc_detects_single_bit_flip(void) {
  uint8_t data[] = {0x01, 0x02, 0x03, 0x04};
  const uint16_t good = ob::crc16_ccitt_false(data, sizeof(data));
  data[2] ^= 0x10;
  TEST_ASSERT_TRUE(good != ob::crc16_ccitt_false(data, sizeof(data)));
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_crc_check_string);
  RUN_TEST(test_crc_empty_is_init_value);
  RUN_TEST(test_crc_detects_single_bit_flip);
  return UNITY_END();
}
