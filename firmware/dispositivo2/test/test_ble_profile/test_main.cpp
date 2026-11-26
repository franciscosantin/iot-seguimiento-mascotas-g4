#include <string.h>

#include "ble_inbox.h"
#include "ble_profile.h"
#include "unity.h"

using namespace ob;

// El unity.h de la PC es un shim minimo: estas dos las define por si faltan.
#ifndef TEST_ASSERT_EQUAL_STRING
#define TEST_ASSERT_EQUAL_STRING(e, a) TEST_ASSERT_TRUE(strcmp((e), (a)) == 0)
#endif
#ifndef TEST_ASSERT_EQUAL_MEMORY
#define TEST_ASSERT_EQUAL_MEMORY(e, a, n) TEST_ASSERT_TRUE(memcmp((e), (a), (n)) == 0)
#endif

void setUp() {}
void tearDown() {}

static void test_name_uses_last_two_bytes_uppercase() {
  const uint8_t uid[6] = {0x24, 0x6F, 0x28, 0xAB, 0xcd, 0x0e};
  char n[kBleNameMax];
  TEST_ASSERT_EQUAL_UINT32(7, ble_device_name(uid, n, sizeof(n)));
  TEST_ASSERT_EQUAL_STRING("OB-CD0E", n);
}

static void test_name_small_buffer_rejected() {
  const uint8_t uid[6] = {1, 2, 3, 4, 5, 6};
  char n[7] = {'x'};
  TEST_ASSERT_EQUAL_UINT32(0, ble_device_name(uid, n, sizeof(n)));
  TEST_ASSERT_EQUAL_UINT32(0, ble_device_name(nullptr, n, 8));
  TEST_ASSERT_EQUAL_UINT32(0, ble_device_name(uid, nullptr, 8));
}

static void test_fw_version_format() {
  char b[kBleFwVersionMax];
  size_t n = ble_format_fw_version(1, 0, 0, b, sizeof(b));
  TEST_ASSERT_EQUAL_UINT32(5, n);
  TEST_ASSERT_EQUAL_MEMORY("1.0.0", b, n);
  n = ble_format_fw_version(255, 100, 9, b, sizeof(b));
  TEST_ASSERT_EQUAL_UINT32(9, n);
  TEST_ASSERT_EQUAL_MEMORY("255.100.9", b, n);
  n = ble_format_fw_version(10, 20, 255, b, sizeof(b));
  TEST_ASSERT_EQUAL_MEMORY("10.20.255", b, n);
  TEST_ASSERT_EQUAL_UINT32(0, ble_format_fw_version(1, 2, 3, b, 15));
}

static void test_constants_match_spec() {
  TEST_ASSERT_EQUAL_STRING("6f76656e-6269-7264-0001-000000000000", kBleUuidService);
  TEST_ASSERT_EQUAL_STRING("6f76656e-6269-7264-0020-000000000000", kBleUuidCommand);
  TEST_ASSERT_EQUAL_STRING("6f76656e-6269-7264-0021-000000000000", kBleUuidCommandAck);
  TEST_ASSERT_EQUAL_STRING("ob.lora.unit", kBleProductId);
  TEST_ASSERT_EQUAL_UINT8(1, kBleProtoVersion);
  // todos los UUID son distintos y de 36 caracteres
  const char* u[] = {kBleUuidService, kBleUuidProductId, kBleUuidDeviceUid, kBleUuidProtoVersion,
                     kBleUuidFwVersion, kBleUuidLocation, kBleUuidStatus, kBleUuidCommand,
                     kBleUuidCommandAck};
  for (size_t i = 0; i < 9; ++i) {
    TEST_ASSERT_EQUAL_UINT32(36, strlen(u[i]));
    for (size_t j = i + 1; j < 9; ++j) TEST_ASSERT_TRUE(strcmp(u[i], u[j]) != 0);
  }
}

// ---- BleWriteInbox ----
static void test_inbox_fifo_order() {
  BleWriteInbox q;
  uint8_t a[] = {1}, b[] = {2, 2}, buf[8];
  TEST_ASSERT_TRUE(q.push(a, 1));
  TEST_ASSERT_TRUE(q.push(b, 2));
  TEST_ASSERT_EQUAL_UINT32(1, q.pop(buf, sizeof(buf)));
  TEST_ASSERT_EQUAL_UINT8(1, buf[0]);
  TEST_ASSERT_EQUAL_UINT32(2, q.pop(buf, sizeof(buf)));
  TEST_ASSERT_EQUAL_UINT32(0, q.pop(buf, sizeof(buf)));
}

static void test_inbox_full_drops_and_counts() {
  BleWriteInbox q;
  uint8_t a[] = {9};
  for (uint8_t i = 0; i < kBleInboxSlots; ++i) TEST_ASSERT_TRUE(q.push(a, 1));
  TEST_ASSERT_FALSE(q.push(a, 1));
  TEST_ASSERT_EQUAL_UINT32(1, q.dropped());
  TEST_ASSERT_EQUAL_UINT8(kBleInboxSlots, q.count());
}

static void test_inbox_truncates_long_write() {
  BleWriteInbox q;
  uint8_t big[100];
  memset(big, 7, sizeof(big));
  uint8_t buf[100];
  TEST_ASSERT_TRUE(q.push(big, sizeof(big)));
  TEST_ASSERT_EQUAL_UINT32(1, q.truncated());
  TEST_ASSERT_EQUAL_UINT32(kBleInboxMaxWrite, q.pop(buf, sizeof(buf)));
}

static void test_inbox_pop_respects_cap_and_still_consumes() {
  BleWriteInbox q;
  uint8_t a[] = {1, 2, 3, 4};
  uint8_t buf[2];
  q.push(a, 4);
  TEST_ASSERT_EQUAL_UINT32(2, q.pop(buf, 2));
  TEST_ASSERT_EQUAL_UINT8(0, q.count());
}

static void test_inbox_wraparound_many_cycles() {
  BleWriteInbox q;
  uint8_t buf[4];
  for (uint8_t i = 0; i < 50; ++i) {
    uint8_t v[1] = {i};
    TEST_ASSERT_TRUE(q.push(v, 1));
    TEST_ASSERT_EQUAL_UINT32(1, q.pop(buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_UINT8(i, buf[0]);
  }
}

static void test_inbox_clear_and_null_and_empty_write() {
  BleWriteInbox q;
  uint8_t a[] = {1};
  q.push(a, 1);
  q.clear();
  uint8_t buf[2];
  TEST_ASSERT_EQUAL_UINT32(0, q.pop(buf, 2));
  TEST_ASSERT_FALSE(q.push(nullptr, 3));
  TEST_ASSERT_TRUE(q.push(a, 0));  // escritura vacia: se acepta (la unidad la rechazara por largo)
  TEST_ASSERT_EQUAL_UINT8(1, q.count());
  TEST_ASSERT_EQUAL_UINT32(0, q.pop(buf, 2));
  TEST_ASSERT_EQUAL_UINT8(0, q.count());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_name_uses_last_two_bytes_uppercase);
  RUN_TEST(test_name_small_buffer_rejected);
  RUN_TEST(test_fw_version_format);
  RUN_TEST(test_constants_match_spec);
  RUN_TEST(test_inbox_fifo_order);
  RUN_TEST(test_inbox_full_drops_and_counts);
  RUN_TEST(test_inbox_truncates_long_write);
  RUN_TEST(test_inbox_pop_respects_cap_and_still_consumes);
  RUN_TEST(test_inbox_wraparound_many_cycles);
  RUN_TEST(test_inbox_clear_and_null_and_empty_write);
  return UNITY_END();
}
