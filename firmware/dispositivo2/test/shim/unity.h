// Subconjunto minimo de la API de Unity, solo para correr los tests con g++
// en la PC (ver Makefile). Con PlatformIO se usa el unity.h real y este
// archivo no interviene. Los tests usan solo macros que existen en Unity.
#pragma once

#include <setjmp.h>
#include <stdio.h>
#include <string.h>

void setUp(void);
void tearDown(void);

static int unity_tests = 0;
static int unity_fails = 0;
static int unity_cur_failed = 0;
static jmp_buf unity_jmp;

#define UNITY_BEGIN() (unity_tests = 0, unity_fails = 0, 0)
#define UNITY_END() \
  (printf("\n%d Tests %d Failures\n", unity_tests, unity_fails), unity_fails ? 1 : 0)

#define RUN_TEST(fn)                              \
  do {                                            \
    unity_tests++;                                \
    unity_cur_failed = 0;                         \
    setUp();                                      \
    if (setjmp(unity_jmp) == 0) {                 \
      fn();                                       \
    }                                             \
    tearDown();                                   \
    printf("%-48s %s\n", #fn, unity_cur_failed ? "FAIL" : "PASS"); \
    if (unity_cur_failed) unity_fails++;          \
  } while (0)

#define UNITY_FAIL_MSG_(...)                                  \
  do {                                                        \
    printf("  FAIL %s:%d: ", __FILE__, __LINE__);             \
    printf(__VA_ARGS__);                                      \
    printf("\n");                                             \
    unity_cur_failed = 1;                                     \
    longjmp(unity_jmp, 1);                                    \
  } while (0)

#define TEST_FAIL_MESSAGE(m) UNITY_FAIL_MSG_("%s", m)
#define TEST_ASSERT_TRUE(c) \
  do { if (!(c)) UNITY_FAIL_MSG_("expected TRUE: %s", #c); } while (0)
#define TEST_ASSERT_FALSE(c) \
  do { if (c) UNITY_FAIL_MSG_("expected FALSE: %s", #c); } while (0)

#define UNITY_EQ_S_(e, a)                                                       \
  do {                                                                          \
    long long e_ = (long long)(e), a_ = (long long)(a);                         \
    if (e_ != a_) UNITY_FAIL_MSG_("expected %lld, got %lld", e_, a_);           \
  } while (0)
#define UNITY_EQ_U_(e, a)                                                       \
  do {                                                                          \
    unsigned long long e_ = (unsigned long long)(e), a_ = (unsigned long long)(a); \
    if (e_ != a_) UNITY_FAIL_MSG_("expected 0x%llX, got 0x%llX", e_, a_);       \
  } while (0)

#define TEST_ASSERT_EQUAL_INT(e, a) UNITY_EQ_S_(e, a)
#define TEST_ASSERT_EQUAL_INT32(e, a) UNITY_EQ_S_(e, a)
#define TEST_ASSERT_EQUAL_UINT8(e, a) UNITY_EQ_U_(e, a)
#define TEST_ASSERT_EQUAL_UINT16(e, a) UNITY_EQ_U_(e, a)
#define TEST_ASSERT_EQUAL_UINT32(e, a) UNITY_EQ_U_(e, a)
#define TEST_ASSERT_EQUAL_HEX8(e, a) UNITY_EQ_U_(e, a)
#define TEST_ASSERT_EQUAL_HEX16(e, a) UNITY_EQ_U_(e, a)

#define TEST_ASSERT_EQUAL_UINT8_ARRAY(e, a, n)                                  \
  do {                                                                          \
    const unsigned char* e_ = (const unsigned char*)(e);                        \
    const unsigned char* a_ = (const unsigned char*)(a);                        \
    for (size_t i_ = 0; i_ < (size_t)(n); ++i_) {                               \
      if (e_[i_] != a_[i_])                                                     \
        UNITY_FAIL_MSG_("byte %zu: expected 0x%02X, got 0x%02X", i_, e_[i_], a_[i_]); \
    }                                                                           \
  } while (0)
