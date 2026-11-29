// Consola de desarrollo: armado de lineas con tope fijo e interpretacion de comandos,
// incluidas entradas mal escritas (es una entrada no confiable mas).
#include <stdlib.h>
#include <string.h>
#include <unity.h>

#include "collar_console.h"

using namespace ob;

void setUp(void) {}
void tearDown(void) {}

static ConsoleKind kind_of(const char* line) { return collar_console_parse(line).kind; }

// ---- Comandos ----
static void test_simple_commands(void) {
  TEST_ASSERT_TRUE(kind_of("help") == ConsoleKind::Help);
  TEST_ASSERT_TRUE(kind_of("  status  ") == ConsoleKind::Status);
  TEST_ASSERT_TRUE(kind_of("req") == ConsoleKind::Request);
  TEST_ASSERT_TRUE(kind_of("") == ConsoleKind::Empty);
  TEST_ASSERT_TRUE(kind_of("   ") == ConsoleKind::Empty);
}

static void test_find_and_interval_carry_their_value(void) {
  ConsoleCommand c = collar_console_parse("find 10");
  TEST_ASSERT_TRUE(c.kind == ConsoleKind::Find);
  TEST_ASSERT_EQUAL_UINT16(10, c.value);
  c = collar_console_parse("find 61");  // fuera de rango: lo rechaza el collar, no la consola
  TEST_ASSERT_TRUE(c.kind == ConsoleKind::Find);
  TEST_ASSERT_EQUAL_UINT16(61, c.value);
  c = collar_console_parse("interval 3601");
  TEST_ASSERT_TRUE(c.kind == ConsoleKind::Interval);
  TEST_ASSERT_EQUAL_UINT16(3601, c.value);
}

static void test_frame_is_typed_alone_with_or_without_spaces(void) {
  ConsoleCommand c = collar_console_parse("AA 55 01 02 0d 04 01 02 02 01 0A 2B 7E");
  TEST_ASSERT_TRUE(c.kind == ConsoleKind::Rx);
  TEST_ASSERT_EQUAL_UINT8(13, c.n);
  TEST_ASSERT_EQUAL_HEX8(0xAA, c.bytes[0]);
  TEST_ASSERT_EQUAL_HEX8(0x0D, c.bytes[4]);
  TEST_ASSERT_EQUAL_HEX8(0x7E, c.bytes[12]);
  c = collar_console_parse("  aa5501  ");
  TEST_ASSERT_TRUE(c.kind == ConsoleKind::Rx);
  TEST_ASSERT_EQUAL_UINT8(3, c.n);
}

static void test_frame_also_accepts_the_rx_prefix_of_the_unit_console(void) {
  const ConsoleCommand c = collar_console_parse("rx AA 55 01 02 0D 04 01 02 02 01 0A 2B 7E");
  TEST_ASSERT_TRUE(c.kind == ConsoleKind::Rx);
  TEST_ASSERT_EQUAL_UINT8(13, c.n);
  TEST_ASSERT_EQUAL_HEX8(0x7E, c.bytes[12]);
}

static void test_bad_input_is_invalid(void) {
  TEST_ASSERT_TRUE(kind_of("find") == ConsoleKind::Invalid);
  TEST_ASSERT_TRUE(kind_of("find -1") == ConsoleKind::Invalid);
  TEST_ASSERT_TRUE(kind_of("find 256") == ConsoleKind::Invalid);
  TEST_ASSERT_TRUE(kind_of("find 10 20") == ConsoleKind::Invalid);
  TEST_ASSERT_TRUE(kind_of("interval 70000") == ConsoleKind::Invalid);
  TEST_ASSERT_TRUE(kind_of("interval 99999999999999") == ConsoleKind::Invalid);
  TEST_ASSERT_TRUE(kind_of("finder 10") == ConsoleKind::Invalid);
  TEST_ASSERT_TRUE(kind_of("help me") == ConsoleKind::Invalid);
  TEST_ASSERT_TRUE(kind_of("rx") == ConsoleKind::Invalid);
  TEST_ASSERT_TRUE(kind_of("rx A") == ConsoleKind::Invalid);
  TEST_ASSERT_TRUE(kind_of("rx AA 5") == ConsoleKind::Invalid);
  TEST_ASSERT_TRUE(kind_of("rx ZZ") == ConsoleKind::Invalid);
  TEST_ASSERT_TRUE(kind_of("A") == ConsoleKind::Invalid);
  TEST_ASSERT_TRUE(kind_of("AA 5") == ConsoleKind::Invalid);
  TEST_ASSERT_TRUE(kind_of("AA 55 ZZ") == ConsoleKind::Invalid);
  TEST_ASSERT_TRUE(kind_of("TX AA 55") == ConsoleKind::Invalid);
  TEST_ASSERT_TRUE(kind_of("otra cosa") == ConsoleKind::Invalid);
}

static void test_frame_rejects_more_bytes_than_fit(void) {
  char line[kConsoleLineMax + 1] = "";
  for (int i = 0; i < kConsoleRxMax; ++i) strcat(line, "AA");
  TEST_ASSERT_TRUE(kind_of(line) == ConsoleKind::Rx);
  strcat(line, "AA");
  TEST_ASSERT_TRUE(kind_of(line) == ConsoleKind::Invalid);
}

static void test_parser_survives_random_lines(void) {
  srand(99);
  const char alphabet[] = "findrxstatuhelpq 0123456789abcdefAF\t-";
  for (int i = 0; i < 5000; ++i) {
    char line[kConsoleLineMax + 1];
    const size_t n = rand() % kConsoleLineMax;
    for (size_t k = 0; k < n; ++k) line[k] = alphabet[rand() % (sizeof(alphabet) - 1)];
    line[n] = '\0';
    const ConsoleCommand c = collar_console_parse(line);
    TEST_ASSERT_TRUE(c.n <= kConsoleRxMax);
  }
}

// ---- Lineas ----
static ConsoleLine::Result push_text(ConsoleLine* l, const char* s) {
  ConsoleLine::Result r = ConsoleLine::Pending;
  for (; *s != '\0'; ++s) r = l->push(*s);
  return r;
}

static void test_line_completes_on_newline(void) {
  ConsoleLine l;
  TEST_ASSERT_TRUE(push_text(&l, "find 10") == ConsoleLine::Pending);
  TEST_ASSERT_TRUE(l.push('\r') == ConsoleLine::Complete);
  TEST_ASSERT_EQUAL_STRING("find 10", l.text());
  TEST_ASSERT_TRUE(l.push('\n') == ConsoleLine::Pending);  // CR LF no genera una linea vacia
  TEST_ASSERT_TRUE(push_text(&l, "req\n") == ConsoleLine::Complete);
  TEST_ASSERT_EQUAL_STRING("req", l.text());
}

static void test_too_long_line_is_discarded_whole(void) {
  ConsoleLine l;
  for (size_t i = 0; i < kConsoleLineMax + 40; ++i) l.push('A');
  TEST_ASSERT_TRUE(l.push('\n') == ConsoleLine::TooLong);
  TEST_ASSERT_TRUE(push_text(&l, "status\n") == ConsoleLine::Complete);
  TEST_ASSERT_EQUAL_STRING("status", l.text());
}

static void test_line_of_exactly_the_limit_is_accepted(void) {
  ConsoleLine l;
  for (size_t i = 0; i < kConsoleLineMax; ++i) l.push('B');
  TEST_ASSERT_TRUE(l.push('\n') == ConsoleLine::Complete);
  TEST_ASSERT_EQUAL_UINT32(kConsoleLineMax, strlen(l.text()));
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_simple_commands);
  RUN_TEST(test_find_and_interval_carry_their_value);
  RUN_TEST(test_frame_is_typed_alone_with_or_without_spaces);
  RUN_TEST(test_frame_also_accepts_the_rx_prefix_of_the_unit_console);
  RUN_TEST(test_bad_input_is_invalid);
  RUN_TEST(test_frame_rejects_more_bytes_than_fit);
  RUN_TEST(test_parser_survives_random_lines);
  RUN_TEST(test_line_completes_on_newline);
  RUN_TEST(test_too_long_line_is_discarded_whole);
  RUN_TEST(test_line_of_exactly_the_limit_is_accepted);
  return UNITY_END();
}
