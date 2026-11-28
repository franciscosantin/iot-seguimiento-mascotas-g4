#include <stdlib.h>
#include <string.h>
#include <string>
#include <unity.h>

#include "../vectors/lora_vectors.h"
#include "ble_sim.h"
#include "console.h"
#include "dev_host.h"
#include "radio_sim.h"
#include "unit.h"

using namespace ob;

void setUp(void) {}
void tearDown(void) {}

static ConsoleCmd parse(const char* line) {
  ConsoleCmd c;
  console_parse(line, &c);
  return c;
}

// =====================================================================
// 1. Parser
// =====================================================================
static void test_blank_lines_are_ignored(void) {
  TEST_ASSERT_EQUAL_INT(ConsoleKind::None, parse("").kind);
  TEST_ASSERT_EQUAL_INT(ConsoleKind::None, parse("   \t ").kind);
  TEST_ASSERT_EQUAL_INT(ConsoleKind::None, parse("\r\n").kind);
}

static void test_simple_words(void) {
  TEST_ASSERT_EQUAL_INT(ConsoleKind::Help, parse("help").kind);
  TEST_ASSERT_EQUAL_INT(ConsoleKind::Status, parse("status").kind);
  TEST_ASSERT_EQUAL_INT(ConsoleKind::Connect, parse("connect").kind);
  TEST_ASSERT_EQUAL_INT(ConsoleKind::Disconnect, parse("disconnect").kind);
  TEST_ASSERT_EQUAL_INT(ConsoleKind::Help, parse("  help\r\n").kind);  // espacios y fin de linea
}

static void test_find_and_interval(void) {
  ConsoleCmd c = parse("find 10");
  TEST_ASSERT_EQUAL_INT(ConsoleKind::FindMe, c.kind);
  TEST_ASSERT_EQUAL_UINT32(10, c.n[0]);
  c = parse("   interval    100  \r\n");
  TEST_ASSERT_EQUAL_INT(ConsoleKind::SetInterval, c.kind);
  TEST_ASSERT_EQUAL_UINT32(100, c.n[0]);
}

// La consola simula a la APP: debe poder mandar valores fuera de rango para que
// la UNIDAD los rechace. Por eso el parser no limita 0..60 ni 5..3600.
static void test_find_and_interval_do_not_limit_the_range(void) {
  TEST_ASSERT_EQUAL_INT(ConsoleKind::FindMe, parse("find 61").kind);
  TEST_ASSERT_EQUAL_INT(ConsoleKind::SetInterval, parse("interval 4").kind);
  TEST_ASSERT_EQUAL_INT(ConsoleKind::FindMe, parse("find 65535").kind);
  TEST_ASSERT_EQUAL_INT(ConsoleKind::Invalid, parse("find 65536").kind);  // ya no entra en 16 bits
}

static void test_raw_command(void) {
  ConsoleCmd c = parse("cmd 7 9 1");
  TEST_ASSERT_EQUAL_INT(ConsoleKind::RawCommand, c.kind);
  TEST_ASSERT_EQUAL_UINT32(7, c.n[0]);
  TEST_ASSERT_EQUAL_UINT32(9, c.n[1]);
  TEST_ASSERT_EQUAL_UINT32(1, c.n[2]);
  TEST_ASSERT_EQUAL_INT(ConsoleKind::Invalid, parse("cmd 7 256 1").kind);  // opcode es de 8 bits
  TEST_ASSERT_EQUAL_INT(ConsoleKind::Invalid, parse("cmd 7 1").kind);      // faltan argumentos
}

static void test_collar_commands(void) {
  ConsoleCmd c = parse("tel 1 2 85");
  TEST_ASSERT_EQUAL_INT(ConsoleKind::CollarTelemetry, c.kind);
  TEST_ASSERT_EQUAL_UINT32(1, c.n[0]);
  TEST_ASSERT_EQUAL_UINT32(2, c.n[1]);
  TEST_ASSERT_EQUAL_UINT32(85, c.n[2]);
  TEST_ASSERT_EQUAL_INT(ConsoleKind::CollarTelemetry, parse("tel 1 0 255").kind);  // 255 = bateria desconocida
  TEST_ASSERT_EQUAL_INT(ConsoleKind::Invalid, parse("tel 1 3 85").kind);           // fix 3 no existe
  TEST_ASSERT_EQUAL_INT(ConsoleKind::Invalid, parse("tel 1 2 150").kind);          // bateria imposible
  TEST_ASSERT_EQUAL_INT(ConsoleKind::Invalid, parse("tel 70000 2 85").kind);
  c = parse("reboot 5");
  TEST_ASSERT_EQUAL_INT(ConsoleKind::CollarReboot, c.kind);
  TEST_ASSERT_EQUAL_UINT32(5, c.n[0]);
  c = parse("ack 7 2 0");
  TEST_ASSERT_EQUAL_INT(ConsoleKind::CollarAck, c.kind);
  TEST_ASSERT_EQUAL_UINT32(7, c.n[0]);
  TEST_ASSERT_EQUAL_INT(ConsoleKind::Invalid, parse("ack 256 2 0").kind);
}

static void test_rx_hex_parsing(void) {
  ConsoleCmd a = parse("rx AA 55 01");
  TEST_ASSERT_EQUAL_INT(ConsoleKind::RawFrame, a.kind);
  TEST_ASSERT_EQUAL_UINT32(3, a.len);
  TEST_ASSERT_EQUAL_HEX8(0xAA, a.bytes[0]);
  TEST_ASSERT_EQUAL_HEX8(0x01, a.bytes[2]);

  ConsoleCmd b = parse("rx aa5501");  // sin espacios, en minuscula
  TEST_ASSERT_EQUAL_INT(ConsoleKind::RawFrame, b.kind);
  TEST_ASSERT_EQUAL_UINT32(3, b.len);

  TEST_ASSERT_EQUAL_INT(ConsoleKind::Invalid, parse("rx AA 5").kind);    // un digito suelto
  TEST_ASSERT_EQUAL_INT(ConsoleKind::Invalid, parse("rx AA5").kind);     // cantidad impar
  TEST_ASSERT_EQUAL_INT(ConsoleKind::Invalid, parse("rx AA 5 5").kind);  // byte partido por espacio
  TEST_ASSERT_EQUAL_INT(ConsoleKind::Invalid, parse("rx GG").kind);      // no es hexadecimal
  TEST_ASSERT_EQUAL_INT(ConsoleKind::Invalid, parse("rx").kind);         // vacio
}

static void test_rx_respects_the_64_byte_limit(void) {
  char line[3 + 2 * 70 + 1];
  strcpy(line, "rx ");
  for (int i = 0; i < 64; ++i) strcat(line, "AB");
  TEST_ASSERT_EQUAL_INT(ConsoleKind::RawFrame, parse(line).kind);
  TEST_ASSERT_EQUAL_UINT32(64, parse(line).len);
  strcat(line, "AB");  // 65 bytes
  TEST_ASSERT_EQUAL_INT(ConsoleKind::Invalid, parse(line).kind);
}

static void test_garbage_input_is_invalid_with_a_reason(void) {
  const char* bad[] = {"hola",          "findx 3",      "find",        "find abc",
                       "find 10 20",    "find -5",      "find 1.5",    "find 10x",
                       "HELP",          "help me",      "connect now", "status 1",
                       "find 99999999999999999999",      "tel 1 2",     "ack 1 2",
                       "\x01\x02\x03",  "rx 41 zz"};
  for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
    const ConsoleCmd c = parse(bad[i]);
    TEST_ASSERT_EQUAL_INT(ConsoleKind::Invalid, c.kind);
    TEST_ASSERT_TRUE(c.error != nullptr);
  }
  ConsoleCmd c;
  TEST_ASSERT_EQUAL_INT(ConsoleKind::Invalid, console_parse(nullptr, &c));
}

static void test_fuzz_parser_never_crashes(void) {
  uint32_t s = 4242;
  for (int iter = 0; iter < 20000; ++iter) {
    s = s * 1664525u + 1013904223u;
    const size_t n = (s >> 24) % 130;
    char* line = static_cast<char*>(malloc(n + 1));  // exacto: ASan ve cualquier lectura de mas
    for (size_t i = 0; i < n; ++i) {
      s = s * 1664525u + 1013904223u;
      // mezcla de texto de comandos y bytes cualquiera (sin '\0' en el medio)
      const char* alphabet = " 0123456789abcdefABCDEFxrtfindelyoc\r\n";
      line[i] = (s & 1) ? alphabet[(s >> 8) % strlen(alphabet)] : static_cast<char>(1 + (s >> 8) % 254);
    }
    line[n] = '\0';
    ConsoleCmd c;
    console_parse(line, &c);
    free(line);
  }
  TEST_ASSERT_TRUE(true);
}

// =====================================================================
// 1b. Armado de lineas desde el puerto serie
// =====================================================================
static void test_line_reader_crlf_gives_one_line_not_two(void) {
  LineReader r;
  const char* text = "find 10\r\n";
  int complete = 0;
  char got[16] = {0};
  for (const char* p = text; *p != '\0'; ++p) {
    if (r.push(*p) == LineReader::Complete) {
      ++complete;
      strncpy(got, r.line(), sizeof(got) - 1);  // se lee justo al recibir Complete
    }
  }
  TEST_ASSERT_EQUAL_INT(1, complete);  // el \n que sigue al \r no genera otra linea
  TEST_ASSERT_EQUAL_INT(0, strcmp(got, "find 10"));
}

static void test_line_reader_returns_each_line_once(void) {
  LineReader r;
  int lines = 0;
  const char* text = "connect\nfind 5\r\n\n\r\nstatus\r";
  char got[3][16];
  for (const char* p = text; *p != '\0'; ++p) {
    if (r.push(*p) == LineReader::Complete) {
      TEST_ASSERT_TRUE(lines < 3);
      strncpy(got[lines], r.line(), 15);
      got[lines][15] = '\0';
      ++lines;
    }
  }
  TEST_ASSERT_EQUAL_INT(3, lines);  // las lineas vacias no cuentan
  TEST_ASSERT_EQUAL_INT(0, strcmp(got[0], "connect"));
  TEST_ASSERT_EQUAL_INT(0, strcmp(got[1], "find 5"));
  TEST_ASSERT_EQUAL_INT(0, strcmp(got[2], "status"));
}

static void test_line_reader_discards_too_long_lines_whole(void) {
  LineReader r;
  for (size_t i = 0; i < kConsoleMaxLine + 50; ++i) TEST_ASSERT_EQUAL_INT(LineReader::Pending, r.push('x'));
  TEST_ASSERT_EQUAL_INT(LineReader::TooLong, r.push('\n'));  // se avisa una sola vez, al final
  // Y despues se recupera: la linea siguiente sale completa, sin restos de la anterior.
  for (const char* p = "help\n"; *p != '\0'; ++p) r.push(*p);
  TEST_ASSERT_EQUAL_INT(0, strcmp(r.line(), "help"));
}

static void test_line_reader_accepts_exactly_the_max_length(void) {
  LineReader r;
  for (size_t i = 0; i < kConsoleMaxLine; ++i) r.push('a');
  TEST_ASSERT_EQUAL_INT(LineReader::Complete, r.push('\n'));
  TEST_ASSERT_EQUAL_UINT32(kConsoleMaxLine, strlen(r.line()));
}

static void test_line_reader_ignores_nul_bytes(void) {
  LineReader r;
  r.push('f'); r.push('\0'); r.push('i'); r.push('n'); r.push('d');
  TEST_ASSERT_EQUAL_INT(LineReader::Complete, r.push('\n'));
  TEST_ASSERT_EQUAL_INT(0, strcmp(r.line(), "find"));
}

// =====================================================================
// 2. Formato
// =====================================================================
static void check_text(const char* expected, const char* got) { TEST_ASSERT_EQUAL_INT(0, strcmp(expected, got)); }

static void test_format_location(void) {
  uint8_t b[kBleLocationLen];
  char out[160];
  BleLocation l = {-346037220, -583815920, kBleHdopUnknown, kBleFix3d, 0};
  ble_encode_location(l, b);
  console_format_location(b, out, sizeof(out));
  check_text("LOCATION lat=-34.6037220 lon=-58.3815920 fix=3d hdop=?", out);

  l.hdop_x100 = 120;
  l.fix = kBleFix2d;
  l.lat_e7 = 5;  // fraccion con ceros a la izquierda
  l.lon_e7 = 0;
  ble_encode_location(l, b);
  console_format_location(b, out, sizeof(out));
  check_text("LOCATION lat=0.0000005 lon=0.0000000 fix=2d hdop=1.20", out);

  BleLocation none = {0, 0, kBleHdopUnknown, kBleFixNone, 0};
  ble_encode_location(none, b);
  console_format_location(b, out, sizeof(out));
  check_text("LOCATION fix=sin fix (la app no dibuja posicion)", out);

  BleLocation extreme = {INT32_MIN, INT32_MAX, 0, kBleFix3d, 0};  // sin desbordes
  ble_encode_location(extreme, b);
  console_format_location(b, out, sizeof(out));
  check_text("LOCATION lat=-214.7483648 lon=214.7483647 fix=3d hdop=0.00", out);
}

static void test_format_status(void) {
  uint8_t b[kBleStatusLen];
  char out[160];
  BleStatus s = {85, -90, 7, true, 3, 2};
  ble_encode_status(s, b);
  console_format_status(b, out, sizeof(out));
  check_text("STATUS bateria=85% rssi=-90dBm snr=7dB collar=ONLINE seq=3 antiguedad=2s", out);

  s.battery_pct = kBleBatteryUnknown;
  s.collar_online = false;
  s.age_s = kBleAgeMax;
  ble_encode_status(s, b);
  console_format_status(b, out, sizeof(out));
  check_text("STATUS bateria=? rssi=-90dBm snr=7dB collar=OFFLINE seq=3 antiguedad=desconocida", out);
}

static void test_format_ack(void) {
  char out[120];
  const uint8_t ok[3] = {7, 0, 0};
  console_format_ack(ok, out, sizeof(out));
  check_text("COMMAND_ACK id=7 resultado=0 OK (confirmado por el collar)", out);
  const uint8_t nores[3] = {0x34, 0x12, 3};  // id 0x1234 en little-endian
  console_format_ack(nores, out, sizeof(out));
  check_text("COMMAND_ACK id=4660 resultado=3 SIN RESPUESTA del collar", out);
  const uint8_t weird[3] = {1, 0, 9};
  console_format_ack(weird, out, sizeof(out));
  check_text("COMMAND_ACK id=1 resultado=9 desconocido", out);
}

static void test_format_never_overflows_a_small_buffer(void) {
  uint8_t b[kBleStatusLen];
  BleStatus s = {85, -90, 7, true, 3, 2};
  ble_encode_status(s, b);
  char small[10];
  memset(small, 'x', sizeof(small));
  const size_t n = console_format_status(b, small, sizeof(small));
  TEST_ASSERT_TRUE(n < sizeof(small));
  TEST_ASSERT_EQUAL_UINT32(n, strlen(small));  // siempre terminado en '\0'
  char one[1] = {'x'};
  TEST_ASSERT_EQUAL_UINT32(0, console_format_status(b, one, 1) == 0 ? 0 : 1);
  TEST_ASSERT_EQUAL_UINT32(0, console_format_status(b, one, 0));
}

// =====================================================================
// 3. Collar simulado: tramas validas segun la especificacion
// =====================================================================
static void test_dev_collar_telemetry_is_a_valid_group4_frame(void) {
  uint8_t b[kMaxFrameLen];
  Frame f;
  size_t n = dev_collar_telemetry(LORA_TEST_DEV_ID, 1, 2, 85, false, b, sizeof(b));
  TEST_ASSERT_TRUE(n > 0);
  TEST_ASSERT_EQUAL_INT(DecodeStatus::Ok, decode_frame(b, n, LORA_TEST_DEV_ID, &f));
  TEST_ASSERT_EQUAL_UINT16(1, f.telemetry.seq);
  TEST_ASSERT_EQUAL_UINT8(2, f.telemetry.fix());
  TEST_ASSERT_TRUE(f.telemetry.continuous_listen());  // collar del Grupo 4: escucha siempre
  TEST_ASSERT_FALSE(f.telemetry.power_save());
  TEST_ASSERT_FALSE(f.telemetry.reboot());
  TEST_ASSERT_EQUAL_INT32(-34603722, f.telemetry.lat_e6);
  TEST_ASSERT_TRUE(telemetry_is_plausible(f.telemetry));
  // Es el mismo frame que el vector oficial (SEQ 1, 3D, bat 85, FIX_AGE 2).
  TEST_ASSERT_EQUAL_UINT32(sizeof(kVecTelemetryBase), n);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecTelemetryBase, b, n);

  n = dev_collar_telemetry(LORA_TEST_DEV_ID, 2, 0, 84, false, b, sizeof(b));  // sin fix
  TEST_ASSERT_EQUAL_INT(DecodeStatus::Ok, decode_frame(b, n, LORA_TEST_DEV_ID, &f));
  TEST_ASSERT_EQUAL_INT32(0, f.telemetry.lat_e6);
  TEST_ASSERT_EQUAL_UINT16(kFixAgeNever, f.telemetry.fix_age_s);

  n = dev_collar_telemetry(LORA_TEST_DEV_ID, 0, 2, 100, true, b, sizeof(b));  // reinicio
  TEST_ASSERT_EQUAL_INT(DecodeStatus::Ok, decode_frame(b, n, LORA_TEST_DEV_ID, &f));
  TEST_ASSERT_TRUE(f.telemetry.reboot());
  TEST_ASSERT_TRUE(f.telemetry.has_fw_version);  // obligatorio con REINICIO = 1
  TEST_ASSERT_EQUAL_UINT8(1, f.telemetry.fw_major);
}

static void test_dev_collar_refuses_to_build_invalid_frames(void) {
  uint8_t b[kMaxFrameLen];
  TEST_ASSERT_EQUAL_UINT32(0, dev_collar_telemetry(LORA_TEST_DEV_ID, 1, 3, 85, false, b, sizeof(b)));
  TEST_ASSERT_EQUAL_UINT32(0, dev_collar_telemetry(LORA_TEST_DEV_ID, 1, 2, 150, false, b, sizeof(b)));
  TEST_ASSERT_EQUAL_UINT32(0, dev_collar_telemetry(LORA_TEST_DEV_ID, 1, 2, 85, false, b, 10));
  TEST_ASSERT_EQUAL_UINT32(0, dev_collar_ack(LORA_TEST_DEV_ID, 1, 2, 9, b, sizeof(b)));  // resultado inexistente
  const size_t n = dev_collar_ack(LORA_TEST_DEV_ID, 2, kCmdFindMe, kAckOk, b, sizeof(b));
  TEST_ASSERT_EQUAL_UINT32(sizeof(kVecAckFindMe), n);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kVecAckFindMe, b, n);  // igual al vector oficial
}

// =====================================================================
// 4. DevHost: la consola maneja la unidad completa
// =====================================================================
struct CapturedOut : IConsoleOut {
  char text[4096];
  size_t len;
  CapturedOut() : len(0) { text[0] = '\0'; }
  void line(const char* t) override {
    const size_t n = strlen(t);
    if (len + n + 2 >= sizeof(text)) return;
    memcpy(text + len, t, n);
    len += n;
    text[len++] = '\n';
    text[len] = '\0';
  }
  bool has(const char* needle) const { return strstr(text, needle) != nullptr; }
  void clear() { len = 0; text[0] = '\0'; }
};

struct Bench {
  RadioSim radio;
  BleSim ble;
  Unit unit;
  CapturedOut out;
  DevHost host;
  explicit Bench(bool allow_collar = true)
      : unit(LORA_TEST_DEV_ID, &radio, &ble, 100),
        host(LORA_TEST_DEV_ID, &radio, &ble, &unit, &out, allow_collar) {}
  // Escribe una linea como si el usuario la tipeara, y deja correr la unidad.
  void type(const char* line, uint32_t now) {
    ConsoleCmd c;
    console_parse(line, &c);
    host.execute(c);
    unit.tick(now);
    host.print_new_notifications();
  }
};

static void test_console_drives_a_find_me_end_to_end(void) {
  Bench b;
  b.unit.tick(0);
  b.type("connect", 100);
  b.type("tel 1 2 85", 1000);
  TEST_ASSERT_TRUE(b.out.has("LOCATION lat=-34.6037220 lon=-58.3815920 fix=3d"));
  TEST_ASSERT_TRUE(b.out.has("STATUS bateria=85%"));
  TEST_ASSERT_TRUE(b.out.has("collar=ONLINE"));

  b.out.clear();
  b.type("find 10", 2000);
  TEST_ASSERT_TRUE(b.out.has("app -> COMMAND id=1 opcode=1 arg=10"));
  TEST_ASSERT_FALSE(b.out.has("COMMAND_ACK"));  // todavia no: nada de "ok" optimista

  // La unidad transmitio el comando por la radio; el "collar" lo confirma.
  // Antes salio el REQUEST_TELEMETRY de la unidad (el collar de la consola no informa su
  // version fuera de un reinicio): se descarta y se busca el FIND_ME.
  uint8_t sent[kMaxFrameLen];
  size_t n = 0;
  Frame f;
  bool found = false;
  while (!found && b.radio.take_sent(sent, sizeof(sent), &n)) {
    TEST_ASSERT_EQUAL_INT(DecodeStatus::Ok, decode_frame(sent, n, LORA_TEST_DEV_ID, &f));
    found = f.command.cmd_code == kCmdFindMe;
  }
  TEST_ASSERT_TRUE(found);
  char line[40];
  snprintf(line, sizeof(line), "ack %u %u 0", static_cast<unsigned>(f.command.cmd_id),
           static_cast<unsigned>(f.command.cmd_code));
  b.out.clear();
  b.type(line, 2100);
  TEST_ASSERT_TRUE(b.out.has("COMMAND_ACK id=1 resultado=0 OK"));
}

static void test_console_command_ids_increment(void) {
  Bench b;
  b.unit.tick(0);
  b.type("connect", 100);
  b.type("find 5", 200);
  b.type("interval 60", 300);
  TEST_ASSERT_TRUE(b.out.has("id=1 opcode=1 arg=5"));
  TEST_ASSERT_TRUE(b.out.has("id=2 opcode=2 arg=60"));
}

static void test_console_can_send_invalid_commands_and_the_unit_rejects_them(void) {
  Bench b;
  b.unit.tick(0);
  b.type("connect", 100);
  b.out.clear();
  b.type("find 61", 200);          // fuera de rango
  b.type("cmd 9 7 1", 300);        // opcode inexistente
  TEST_ASSERT_TRUE(b.out.has("COMMAND_ACK id=1 resultado=2 NO SOPORTADO"));
  TEST_ASSERT_TRUE(b.out.has("COMMAND_ACK id=9 resultado=2 NO SOPORTADO"));
  TEST_ASSERT_EQUAL_UINT32(0, b.radio.sent_total());  // nada salio por la radio
}

static void test_console_without_connection_says_so(void) {
  Bench b;
  b.unit.tick(0);
  b.type("find 10", 100);
  TEST_ASSERT_TRUE(b.out.has("la app no esta conectada"));
  TEST_ASSERT_EQUAL_UINT32(0, b.radio.sent_total());
}

static void test_console_raw_frames_exercise_the_validation(void) {
  Bench b;
  b.unit.tick(0);
  // Trama con CRC invalido (se descarta en silencio) seguida de una valida.
  b.type("rx AA 55 01 01 17 04 01 00 01 06 FD EF FD 36 FC 85 2A E8 55 00 02 00 00", 100);
  TEST_ASSERT_FALSE(b.unit.link().has_data());
  b.type("rx AA 55 01 01 17 04 01 00 01 06 FD EF FD 36 FC 85 2A E8 55 00 02 CD 69", 200);  // vector oficial
  TEST_ASSERT_TRUE(b.unit.link().has_data());
}

static void test_console_reboot_and_status(void) {
  Bench b;
  b.unit.tick(0);
  b.type("tel 5 2 90", 1000);
  b.type("reboot 0", 2000);  // el collar se reinicia: SEQ vuelve a 0 y trae FW_VERSION
  TEST_ASSERT_EQUAL_UINT32(1, b.unit.link().stats().reboot_frames);
  uint8_t fw[3];
  TEST_ASSERT_TRUE(b.unit.link().fw_version(fw));
  b.out.clear();
  b.type("status", 3000);
  TEST_ASSERT_TRUE(b.out.has("collar=ONLINE"));
  TEST_ASSERT_TRUE(b.out.has("reinicios=1"));
}

static void test_status_shows_corrupted_frames_from_the_radio(void) {
  Bench b;
  b.unit.tick(0);
  // vector oficial con el ultimo byte cambiado: el CRC no cierra
  b.type("rx AA 55 01 01 17 04 01 00 01 06 FD EF FD 36 FC 85 2A E8 55 00 02 CD 6A", 200);
  TEST_ASSERT_FALSE(b.unit.link().has_data());  // no se uso
  b.out.clear();
  b.type("status", 300);
  TEST_ASSERT_TRUE(b.out.has("crc_malo=1"));
  b.out.clear();
  b.type("rx 00 00", 400);
  b.type("status", 500);
  TEST_ASSERT_TRUE(b.out.has("crc_malo=1"));  // el ruido no cuenta como CRC malo
}

static void test_sent_command_is_described_with_its_radio_id(void) {
  Bench b;
  b.unit.tick(0);
  b.type("connect", 10);
  b.type("tel 1 2 85", 100);
  b.out.clear();
  b.type("find 5", 200);
  uint8_t fr[kMaxFrameLen];
  size_t n = 0;
  bool seen = false;
  while (b.radio.take_sent(fr, sizeof(fr), &n)) {
    Frame f;
    if (decode_frame(fr, n, LORA_TEST_DEV_ID, &f) == DecodeStatus::Ok && f.type == FrameType::Command &&
        f.command.cmd_code == 0x02) {
      b.host.describe_sent_frame(fr, n);
      char want[40];
      snprintf(want, sizeof(want), "radio_id=%u codigo=2", static_cast<unsigned>(f.command.cmd_id));
      TEST_ASSERT_TRUE(b.out.has(want));
      TEST_ASSERT_TRUE(b.out.has("ack "));
      seen = true;
    }
  }
  TEST_ASSERT_TRUE(seen);
  b.out.clear();
  b.host.describe_sent_frame(fr, 0);  // basura: no imprime nada ni rompe
  TEST_ASSERT_FALSE(b.out.has("COMANDO"));
}

static void test_collar_simulation_can_be_disabled(void) {
  Bench b(false);  // "produccion": el collar simulado no puede inyectar tramas
  b.unit.tick(0);
  b.type("tel 1 2 85", 100);
  b.type("reboot 0", 200);
  b.type("ack 1 2 0", 300);
  b.type("rx AA 55", 400);
  TEST_ASSERT_FALSE(b.unit.link().online());
  TEST_ASSERT_EQUAL_UINT32(0, b.unit.stats().rx_frames);
  TEST_ASSERT_TRUE(b.out.has("desactivado"));
  b.out.clear();
  b.type("connect", 500);  // lo demas sigue funcionando
  TEST_ASSERT_TRUE(b.out.has("app conectada"));
}

static void test_invalid_console_lines_report_the_error_and_change_nothing(void) {
  Bench b;
  b.unit.tick(0);
  b.type("find", 100);
  b.type("blah", 200);
  TEST_ASSERT_TRUE(b.out.has("error: uso: find"));
  TEST_ASSERT_TRUE(b.out.has("error: comando desconocido"));
  TEST_ASSERT_EQUAL_UINT32(0, b.radio.sent_total());
}

static void test_help_lists_every_command(void) {
  const char* h = console_help_text();
  const char* words[] = {"connect", "disconnect", "find", "interval", "cmd", "status", "tel", "reboot", "ack", "rx"};
  for (size_t i = 0; i < sizeof(words) / sizeof(words[0]); ++i) TEST_ASSERT_TRUE(strstr(h, words[i]) != nullptr);
}

static void test_line_reader_with_custom_storage_accepts_long_lines() {
  char store[301];
  LineReader r(store, 300);
  std::string line(250, 'a');
  LineReader::Result res = LineReader::Pending;
  for (size_t i = 0; i < line.size(); ++i) res = r.push(line[i]);
  TEST_ASSERT_TRUE(res == LineReader::Pending);
  TEST_ASSERT_TRUE(r.push('\n') == LineReader::Complete);
  TEST_ASSERT_EQUAL_UINT32(250, strlen(r.line()));
  // y el tope propio se respeta: nada se escribe fuera de `store`
  std::string huge(400, 'b');
  for (size_t i = 0; i < huge.size(); ++i) r.push(huge[i]);
  TEST_ASSERT_TRUE(r.push('\n') == LineReader::TooLong);
  TEST_ASSERT_TRUE(strlen(store) <= 300);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_blank_lines_are_ignored);
  RUN_TEST(test_simple_words);
  RUN_TEST(test_find_and_interval);
  RUN_TEST(test_find_and_interval_do_not_limit_the_range);
  RUN_TEST(test_raw_command);
  RUN_TEST(test_collar_commands);
  RUN_TEST(test_rx_hex_parsing);
  RUN_TEST(test_rx_respects_the_64_byte_limit);
  RUN_TEST(test_garbage_input_is_invalid_with_a_reason);
  RUN_TEST(test_fuzz_parser_never_crashes);
  RUN_TEST(test_line_reader_crlf_gives_one_line_not_two);
  RUN_TEST(test_line_reader_returns_each_line_once);
  RUN_TEST(test_line_reader_discards_too_long_lines_whole);
  RUN_TEST(test_line_reader_accepts_exactly_the_max_length);
  RUN_TEST(test_line_reader_ignores_nul_bytes);
  RUN_TEST(test_format_location);
  RUN_TEST(test_format_status);
  RUN_TEST(test_format_ack);
  RUN_TEST(test_format_never_overflows_a_small_buffer);
  RUN_TEST(test_dev_collar_telemetry_is_a_valid_group4_frame);
  RUN_TEST(test_status_shows_corrupted_frames_from_the_radio);
  RUN_TEST(test_sent_command_is_described_with_its_radio_id);
  RUN_TEST(test_dev_collar_refuses_to_build_invalid_frames);
  RUN_TEST(test_console_drives_a_find_me_end_to_end);
  RUN_TEST(test_console_command_ids_increment);
  RUN_TEST(test_console_can_send_invalid_commands_and_the_unit_rejects_them);
  RUN_TEST(test_console_without_connection_says_so);
  RUN_TEST(test_console_raw_frames_exercise_the_validation);
  RUN_TEST(test_console_reboot_and_status);
  RUN_TEST(test_collar_simulation_can_be_disabled);
  RUN_TEST(test_invalid_console_lines_report_the_error_and_change_nothing);
  RUN_TEST(test_help_lists_every_command);
  RUN_TEST(test_line_reader_with_custom_storage_accepts_long_lines);
  return UNITY_END();
}
