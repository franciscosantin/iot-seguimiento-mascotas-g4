// Ejecuta setup() y loop() de src/main.cpp (entorno de consola) con el Arduino de mentira
// y el TinyGPS++ real. Es un solo arranque: los casos corren en orden y comparten estado.
#include <unity.h>

#include <Arduino.h>

#include "config.h"

void setup();
void loop();

void setUp(void) {}
void tearDown(void) {}

static const char kRebootVectorTx[] =
    "\nAA 55 01 01 1C 04 01 00 00 16 FD EF FD 36 FC 85 2A E8 64 00 00 01 03 01 00 00 32 6E\n";
static const char kFindMeVectorRx[] = "AA 55 01 02 0D 04 01 02 02 01 0A 2B 7E\n";
static const char kAckVectorTx[] = "\nAA 55 01 03 0C 04 01 02 02 00 52 3C\n";

static void run_ms(unsigned long ms) {
  for (unsigned long t = 0; t < ms; t += 5) {
    stub::now_ms += 5;
    loop();
  }
}

static bool printed(const char* text) { return Serial.out.find(text) != std::string::npos; }

static void type_line(const char* line) {
  Serial.out.clear();
  Serial.in += line;
  run_ms(50);
}

// ---- Casos, en orden ----
static void test_boot_prints_banner_and_sends_the_official_reboot_frame(void) {
  stub::analog_value[BATTERY_PIN] = 1023;
  setup();
  loop();
  TEST_ASSERT_TRUE(printed("Collar Grupo 4 listo. DEV_ID 0x0401 fw 1.0.0"));
  TEST_ASSERT_TRUE(printed(kRebootVectorTx));
  TEST_ASSERT_TRUE(printed("collar -> unidad: telemetria seq=0 gps=3D edad=0s bat=100% reinicio fw=1.0.0"));
  TEST_ASSERT_TRUE(stub::wdt_enabled);
  TEST_ASSERT_FALSE(stub::tone_on);
  TEST_ASSERT_EQUAL_INT(LOW, stub::pin_level[LED_PIN]);
}

static void test_watchdog_is_fed_every_loop(void) {
  const unsigned long before = stub::wdt_resets;
  run_ms(500);
  TEST_ASSERT_EQUAL_UINT32(before + 100, stub::wdt_resets);
}

static void test_official_find_me_vector_sounds_and_gets_the_official_ack(void) {
  type_line(kFindMeVectorRx);
  TEST_ASSERT_TRUE(printed("unidad -> collar: comando id=2 codigo=2 params=0A"));
  TEST_ASSERT_TRUE(printed(kAckVectorTx));
  TEST_ASSERT_TRUE(printed("collar -> unidad: ack id=2 codigo=2 resultado=OK"));

  bool on = false, off = false;
  for (int i = 0; i < 200; ++i) {
    run_ms(5);
    if (stub::tone_on && stub::pin_level[LED_PIN] == HIGH) on = true;
    if (!stub::tone_on && stub::pin_level[LED_PIN] == LOW) off = true;
  }
  TEST_ASSERT_TRUE(on && off);  // intermitente, buzzer y LED juntos

  // Una retransmision a los 5 s recibe el mismo ACK y no reinicia los 10 s del aviso.
  run_ms(4000);
  type_line(kFindMeVectorRx);
  TEST_ASSERT_TRUE(printed(kAckVectorTx));
  run_ms(5000);
  TEST_ASSERT_FALSE(stub::tone_on);
  TEST_ASSERT_EQUAL_INT(LOW, stub::pin_level[LED_PIN]);
  const unsigned beeps = stub::tone_starts;
  run_ms(3000);
  TEST_ASSERT_EQUAL_UINT32(beeps, stub::tone_starts);  // se apago solo y no vuelve a sonar
}

static void test_find_and_stop_from_console(void) {
  type_line("find 30\n");
  TEST_ASSERT_TRUE(printed("resultado=OK"));
  run_ms(1000);
  TEST_ASSERT_TRUE(stub::tone_starts > 0);
  type_line("status\n");
  TEST_ASSERT_TRUE(printed("buscar=2"));
  type_line("find 0\n");
  TEST_ASSERT_TRUE(printed("resultado=OK"));
  run_ms(500);
  TEST_ASSERT_FALSE(stub::tone_on);
}

static void test_invalid_parameters_are_rejected(void) {
  type_line("find 61\n");
  TEST_ASSERT_TRUE(printed("resultado=PARAMETRO_INVALIDO"));
  TEST_ASSERT_FALSE(stub::tone_on);
  type_line("interval 4\n");
  TEST_ASSERT_TRUE(printed("resultado=PARAMETRO_INVALIDO"));
}

static void test_interval_command_changes_the_period(void) {
  type_line("interval 5\n");
  TEST_ASSERT_TRUE(printed("resultado=OK"));
  type_line("status\n");
  TEST_ASSERT_TRUE(printed("estado: intervalo=5s"));
  Serial.out.clear();
  run_ms(30000);
  size_t frames = 0;
  for (size_t at = Serial.out.find("telemetria seq="); at != std::string::npos;
       at = Serial.out.find("telemetria seq=", at + 1)) {
    ++frames;
  }
  TEST_ASSERT_TRUE(frames >= 5 && frames <= 7);
}

static void test_request_telemetry_carries_fw_version_without_reboot_flag(void) {
  type_line("req\n");
  TEST_ASSERT_TRUE(printed("resultado=OK"));
  TEST_ASSERT_TRUE(printed("fw=1.0.0"));
  TEST_ASSERT_FALSE(printed("reinicio"));
}

static void test_battery_reading_reaches_the_frame(void) {
  stub::analog_value[BATTERY_PIN] = 512;
  Serial.out.clear();
  run_ms(6000);
  TEST_ASSERT_TRUE(printed("bat=50%"));
}

static void test_gps_switch_off_reports_no_fix_with_zero_coordinates(void) {
  stub::pin_level[GPS_SIM_NOFIX_PIN] = LOW;
  run_ms(7000);
  Serial.out.clear();
  run_ms(6000);
  TEST_ASSERT_TRUE(printed("gps=NO edad="));
  // seq(2) flags(1) y despues ocho bytes de LAT/LON en cero
  TEST_ASSERT_TRUE(printed(" 04 00 00 00 00 00 00 00 00 "));
  TEST_ASSERT_FALSE(printed("gps=3D"));

  stub::pin_level[GPS_SIM_NOFIX_PIN] = HIGH;
  run_ms(2000);
  Serial.out.clear();
  run_ms(6000);
  TEST_ASSERT_TRUE(printed("gps=3D edad=0s"));
}

static void test_bad_console_input_does_not_break_anything(void) {
  type_line("cualquier cosa\n");
  TEST_ASSERT_TRUE(printed("error: no es un comando ni una trama"));
  std::string big(300, 'x');
  big += "\n";
  type_line(big.c_str());
  TEST_ASSERT_TRUE(printed("error: linea demasiado larga"));
  type_line("AA 55 01 02 0D 04 01 02 02 01 0A 00 00\n");
  TEST_ASSERT_TRUE(printed("unidad -> collar: trama descartada, motivo: CRC incorrecto"));
  TEST_ASSERT_FALSE(printed("collar -> unidad"));
  // Una telemetria o un ACK que llegan al collar no son comandos: sin respuesta.
  type_line("AA 55 01 03 0C 04 01 02 02 00 52 3C\n");
  TEST_ASSERT_TRUE(printed("unidad -> collar: trama descartada, motivo: no es un comando"));
  TEST_ASSERT_FALSE(printed("collar -> unidad"));
  // Con bytes de mas alrededor, la consola muestra la trama que el collar encuentra y atiende.
  type_line("00 11 AA 55 01 02 0C 04 01 04 03 00 6B CC 22\n");
  TEST_ASSERT_TRUE(printed("unidad -> collar: comando id=4 codigo=3 params=\nAA 55 01 02 0C 04 01 04 03 00 6B CC\n"));
  TEST_ASSERT_FALSE(printed("descartada"));
  TEST_ASSERT_TRUE(printed("collar -> unidad: ack id=4 codigo=3 resultado=OK"));
  type_line("status\n");
  TEST_ASSERT_TRUE(printed("crc_malo=1"));
  TEST_ASSERT_TRUE(printed("rx_desc=1"));
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_boot_prints_banner_and_sends_the_official_reboot_frame);
  RUN_TEST(test_watchdog_is_fed_every_loop);
  RUN_TEST(test_official_find_me_vector_sounds_and_gets_the_official_ack);
  RUN_TEST(test_find_and_stop_from_console);
  RUN_TEST(test_invalid_parameters_are_rejected);
  RUN_TEST(test_interval_command_changes_the_period);
  RUN_TEST(test_request_telemetry_carries_fw_version_without_reboot_flag);
  RUN_TEST(test_battery_reading_reaches_the_frame);
  RUN_TEST(test_gps_switch_off_reports_no_fix_with_zero_coordinates);
  RUN_TEST(test_bad_console_input_does_not_break_anything);
  return UNITY_END();
}
