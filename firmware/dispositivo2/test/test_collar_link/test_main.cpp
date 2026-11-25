#include <string.h>
#include <unity.h>

#include "collar_link.h"
#include "frame_codec.h"

using namespace ob;

void setUp(void) {}
void tearDown(void) {}

// FLAGS: bits 0-1 = FIX (2 = 3D), bit 2 = escucha continua, bit 3 = ahorro, bit 4 = reinicio
static const uint8_t kFlags3dListen = 0x06;
static const uint8_t kFlagsReboot = 0x16;
static const uint8_t kFlagsPowerSave = 0x0A;  // 3D + ahorro, sin escucha continua

static Telemetry tel(uint16_t seq, uint8_t flags = kFlags3dListen) {
  Telemetry t;
  memset(&t, 0, sizeof(t));
  t.seq = seq;
  t.flags = flags;
  t.lat_e6 = -34603722;
  t.lon_e6 = -58381592;
  t.battery_pct = 85;
  t.fix_age_s = 2;
  return t;
}

#define RX(link, t, now) (link).on_telemetry((t), -90, 7, (now))

// =====================================================================
// 1. Estado inicial
// =====================================================================
static void test_initial_state(void) {
  CollarLink l;
  TEST_ASSERT_FALSE(l.online());
  TEST_ASSERT_FALSE(l.has_data());
  TEST_ASSERT_EQUAL_UINT32(kSecondsUnknown, l.seconds_since_data(5000));
  TEST_ASSERT_FALSE(l.continuous_listen());  // conservador sin datos
  uint8_t fw[3];
  TEST_ASSERT_FALSE(l.fw_version(fw));
  TEST_ASSERT_FALSE(l.poll(1000000));  // sin datos no hay evento de "offline"
}

// =====================================================================
// 2. Aceptar y guardar
// =====================================================================
static void test_first_telemetry_is_accepted(void) {
  CollarLink l;
  RxOutcome o = l.on_telemetry(tel(1), -92, 7, 1000);
  TEST_ASSERT_EQUAL_INT(RxResult::Accepted, o.result);
  TEST_ASSERT_TRUE(o.online_changed);
  TEST_ASSERT_TRUE(l.online());
  TEST_ASSERT_TRUE(l.has_data());
  TEST_ASSERT_EQUAL_UINT16(1, l.last().seq);
  TEST_ASSERT_EQUAL_INT32(-34603722, l.last().lat_e6);
  TEST_ASSERT_EQUAL_INT(-92, l.rssi_dbm());
  TEST_ASSERT_EQUAL_INT(7, l.snr_db());
  TEST_ASSERT_TRUE(l.continuous_listen());
  TEST_ASSERT_EQUAL_UINT32(1, l.stats().accepted);
}

static void test_second_telemetry_does_not_report_online_change(void) {
  CollarLink l;
  RX(l, tel(1), 1000);
  RxOutcome o = RX(l, tel(2), 16000);
  TEST_ASSERT_EQUAL_INT(RxResult::Accepted, o.result);
  TEST_ASSERT_FALSE(o.online_changed);
}

// =====================================================================
// 3. Duplicados: ultimos 4 SEQ
// =====================================================================
static void test_duplicate_is_rejected_but_proves_life(void) {
  CollarLink l;
  RX(l, tel(5), 1000);

  Telemetry dup = tel(5);
  dup.battery_pct = 10;  // si se aceptara, cambiaria el dato guardado
  RxOutcome o = RX(l, dup, 30000);

  TEST_ASSERT_EQUAL_INT(RxResult::Duplicate, o.result);
  TEST_ASSERT_EQUAL_UINT8(85, l.last().battery_pct);          // el dato NO se piso
  TEST_ASSERT_EQUAL_UINT32(1, l.stats().duplicates);
  // Pero la trama llego: el enlace esta vivo, aunque el dato no sea nuevo...
  TEST_ASSERT_FALSE(l.poll(30000 + 59000));
  // ...y la antiguedad de la POSICION sigue contando desde la ultima aceptada.
  TEST_ASSERT_EQUAL_UINT32(29, l.seconds_since_data(30000));
}

static void test_history_remembers_only_last_four(void) {
  CollarLink l;
  for (uint16_t s = 1; s <= 4; ++s) RX(l, tel(s), 1000 * s);  // historial: 1,2,3,4
  RX(l, tel(5), 5000);                                        // historial: 2,3,4,5
  RxOutcome old = RX(l, tel(1), 6000);                        // el 1 ya no esta
  TEST_ASSERT_EQUAL_INT(RxResult::Accepted, old.result);      // limite conocido y documentado
  TEST_ASSERT_EQUAL_INT(RxResult::Duplicate, RX(l, tel(5), 7000).result);  // el 5 si
  TEST_ASSERT_EQUAL_INT(RxResult::Duplicate, RX(l, tel(4), 8000).result);
}

// =====================================================================
// 4. Reinicio del collar
// =====================================================================
static void test_reboot_flag_clears_history(void) {
  CollarLink l;
  RX(l, tel(5), 1000);
  RX(l, tel(6), 2000);
  // El collar se reinicio y vuelve a empezar en SEQ 5: sin REINICIO seria duplicado.
  RxOutcome o = RX(l, tel(5, kFlagsReboot), 3000);
  TEST_ASSERT_EQUAL_INT(RxResult::Accepted, o.result);
  TEST_ASSERT_EQUAL_UINT32(1, l.stats().reboot_frames);
  TEST_ASSERT_EQUAL_UINT16(5, l.last().seq);
}

static void test_without_reboot_flag_same_seq_is_duplicate(void) {
  CollarLink l;
  RX(l, tel(5), 1000);
  RX(l, tel(6), 2000);
  TEST_ASSERT_EQUAL_INT(RxResult::Duplicate, RX(l, tel(5), 3000).result);
}

static void test_reboot_does_not_count_lost_frames(void) {
  CollarLink l;
  RX(l, tel(900), 1000);
  RX(l, tel(0, kFlagsReboot), 2000);  // salto "hacia atras": no es perdida ni desorden
  RX(l, tel(1, kFlagsReboot), 3000);
  TEST_ASSERT_EQUAL_UINT32(0, l.stats().lost);
  TEST_ASSERT_EQUAL_UINT32(0, l.stats().out_of_order);
}

static void test_reboot_forgets_report_interval(void) {
  CollarLink l;
  RX(l, tel(1), 1000);
  l.set_report_interval_s(200);
  TEST_ASSERT_EQUAL_UINT32(430, l.offline_timeout_s());  // 2 x 200 + 30
  RX(l, tel(0, kFlagsReboot), 2000);                      // el collar volvio a su intervalo por defecto
  TEST_ASSERT_EQUAL_UINT32(60, l.offline_timeout_s());
}

// =====================================================================
// 5. Trazabilidad: perdidas y desorden
// =====================================================================
static void test_lost_frames_are_counted(void) {
  CollarLink l;
  RX(l, tel(10), 1000);
  RX(l, tel(11), 2000);   // consecutivo: 0 perdidas
  TEST_ASSERT_EQUAL_UINT32(0, l.stats().lost);
  RX(l, tel(15), 3000);   // faltaron 12, 13 y 14
  TEST_ASSERT_EQUAL_UINT32(3, l.stats().lost);
}

static void test_seq_wraparound_is_not_a_loss(void) {
  CollarLink l;
  RX(l, tel(65535), 1000);
  RX(l, tel(0), 2000);
  TEST_ASSERT_EQUAL_UINT32(0, l.stats().lost);
  TEST_ASSERT_EQUAL_UINT32(0, l.stats().out_of_order);
  RX(l, tel(2), 3000);  // se salto el 1
  TEST_ASSERT_EQUAL_UINT32(1, l.stats().lost);
}

static void test_out_of_order_is_counted_and_accepted(void) {
  CollarLink l;
  RX(l, tel(20), 1000);
  RxOutcome o = RX(l, tel(15), 2000);  // retrocede: no esta en el historial de 4
  TEST_ASSERT_EQUAL_INT(RxResult::Accepted, o.result);  // limite conocido: no se rechaza
  TEST_ASSERT_EQUAL_UINT32(1, l.stats().out_of_order);
  TEST_ASSERT_EQUAL_UINT32(0, l.stats().lost);
}

// =====================================================================
// 6. Datos absurdos: la trama prueba vida pero el dato no se guarda
// =====================================================================
static void test_implausible_data_is_dropped_but_link_is_alive(void) {
  CollarLink l;
  Telemetry bad = tel(1, 0x03);  // FIX = 3: no existe
  RxOutcome o = RX(l, bad, 1000);
  TEST_ASSERT_EQUAL_INT(RxResult::InvalidData, o.result);
  TEST_ASSERT_TRUE(o.online_changed);
  TEST_ASSERT_TRUE(l.online());
  TEST_ASSERT_FALSE(l.has_data());  // nada se guardo
  TEST_ASSERT_EQUAL_UINT32(1, l.stats().invalid);
  TEST_ASSERT_EQUAL_UINT32(0, l.stats().accepted);

  // El SEQ de una trama descartada no cuenta: la siguiente con el mismo SEQ se acepta.
  TEST_ASSERT_EQUAL_INT(RxResult::Accepted, RX(l, tel(1), 2000).result);
}

static void test_out_of_range_latitude_is_dropped(void) {
  CollarLink l;
  RX(l, tel(1), 1000);
  Telemetry bad = tel(2);
  bad.lat_e6 = 95000000;  // 95 grados
  TEST_ASSERT_EQUAL_INT(RxResult::InvalidData, RX(l, bad, 2000).result);
  TEST_ASSERT_EQUAL_UINT16(1, l.last().seq);  // sigue la ultima buena
}

// =====================================================================
// 7. Online / offline
// =====================================================================
static void test_offline_after_60s_when_interval_unknown(void) {
  CollarLink l;
  RX(l, tel(1), 1000);
  TEST_ASSERT_FALSE(l.poll(1000 + 59999));
  TEST_ASSERT_TRUE(l.online());
  TEST_ASSERT_TRUE(l.poll(1000 + 60000));  // justo en el limite: ya es offline
  TEST_ASSERT_FALSE(l.online());
  TEST_ASSERT_FALSE(l.poll(1000 + 70000));  // el evento se informa UNA sola vez
}

static void test_offline_timeout_follows_interval(void) {
  CollarLink l;
  RX(l, tel(1), 1000);
  l.set_report_interval_s(100);  // 2 x 100 + 30 = 230 s
  TEST_ASSERT_EQUAL_UINT32(230, l.offline_timeout_s());
  TEST_ASSERT_FALSE(l.poll(1000 + 229999));
  TEST_ASSERT_TRUE(l.poll(1000 + 230000));
}

static void test_offline_timeout_formula_edges(void) {
  CollarLink l;
  l.set_report_interval_s(5);     // 2 x 5 + 30 = 40 -> sube al minimo
  TEST_ASSERT_EQUAL_UINT32(60, l.offline_timeout_s());
  l.set_report_interval_s(15);    // 60
  TEST_ASSERT_EQUAL_UINT32(60, l.offline_timeout_s());
  l.set_report_interval_s(16);    // 62
  TEST_ASSERT_EQUAL_UINT32(62, l.offline_timeout_s());
  l.set_report_interval_s(3600);  // 7230
  TEST_ASSERT_EQUAL_UINT32(7230, l.offline_timeout_s());
}

static void test_invalid_interval_is_ignored(void) {
  CollarLink l;
  l.set_report_interval_s(4);
  l.set_report_interval_s(3601);
  l.set_report_interval_s(0);
  TEST_ASSERT_EQUAL_UINT32(60, l.offline_timeout_s());  // sigue sin conocerse
}

static void test_power_save_collar_gets_longer_timeout_when_interval_unknown(void) {
  CollarLink l;
  RX(l, tel(1, kFlagsPowerSave), 1000);
  TEST_ASSERT_TRUE(l.power_save());
  TEST_ASSERT_FALSE(l.continuous_listen());
  TEST_ASSERT_EQUAL_UINT32(360, l.offline_timeout_s());
  TEST_ASSERT_FALSE(l.poll(1000 + 100000));  // un collar en ahorro no esta "offline" a los 60 s
}

static void test_comes_back_online_with_telemetry_or_ack(void) {
  CollarLink l;
  RX(l, tel(1), 1000);
  TEST_ASSERT_TRUE(l.poll(1000 + 60000));
  TEST_ASSERT_FALSE(l.online());
  RxOutcome o = RX(l, tel(2), 100000);
  TEST_ASSERT_TRUE(o.online_changed);
  TEST_ASSERT_TRUE(l.online());

  TEST_ASSERT_TRUE(l.poll(100000 + 60000));
  TEST_ASSERT_TRUE(l.on_ack(-100, 3, 200000));   // un ACK tambien prueba vida
  TEST_ASSERT_TRUE(l.online());
  TEST_ASSERT_FALSE(l.on_ack(-100, 3, 201000));  // ya estaba online: sin cambio
}

static void test_ack_alone_makes_collar_online_without_data(void) {
  CollarLink l;
  TEST_ASSERT_TRUE(l.on_ack(-95, 5, 1000));
  TEST_ASSERT_TRUE(l.online());
  TEST_ASSERT_FALSE(l.has_data());
  TEST_ASSERT_EQUAL_INT(-95, l.rssi_dbm());
}

// =====================================================================
// 8. millis() que da la vuelta (~49 dias)
// =====================================================================
static void test_millis_wraparound(void) {
  CollarLink l;
  const uint32_t t0 = 0xFFFFFF00u;  // 256 ms antes de que millis() de la vuelta
  RX(l, tel(1), t0);
  TEST_ASSERT_FALSE(l.poll(59000));            // transcurrieron 59256 ms
  TEST_ASSERT_EQUAL_UINT32(59, l.seconds_since_data(59000));
  TEST_ASSERT_TRUE(l.poll(60000));             // 60256 ms >= 60000
}

// =====================================================================
// 9. Antiguedad saturada
// =====================================================================
static void test_seconds_since_data(void) {
  CollarLink l;
  RX(l, tel(1), 1000);
  TEST_ASSERT_EQUAL_UINT32(0, l.seconds_since_data(1000));
  TEST_ASSERT_EQUAL_UINT32(5, l.seconds_since_data(6999));
  TEST_ASSERT_EQUAL_UINT32(6, l.seconds_since_data(7000));
}

static void test_stale_data_stays_unknown_and_recovers(void) {
  CollarLink l;
  RX(l, tel(1), 0);
  l.poll(kDataStaleAfterS * 1000u - 1000u);
  TEST_ASSERT_EQUAL_UINT32(kDataStaleAfterS - 1, l.seconds_since_data(kDataStaleAfterS * 1000u - 1000u));
  l.poll(kDataStaleAfterS * 1000u);
  TEST_ASSERT_EQUAL_UINT32(kSecondsUnknown, l.seconds_since_data(kDataStaleAfterS * 1000u));
  // Aunque millis() siguiera corriendo hasta dar la vuelta, no vuelve a parecer fresca:
  TEST_ASSERT_EQUAL_UINT32(kSecondsUnknown, l.seconds_since_data(3u));
  // Un dato nuevo la recupera.
  RX(l, tel(2), 3);
  TEST_ASSERT_EQUAL_UINT32(0, l.seconds_since_data(3));
}

// =====================================================================
// 10. Firmware del collar
// =====================================================================
static void test_fw_version_is_kept_across_telemetry_without_tlv(void) {
  CollarLink l;
  Telemetry t = tel(0, kFlagsReboot);
  t.has_fw_version = true;
  t.fw_major = 1; t.fw_minor = 2; t.fw_patch = 3;
  RX(l, t, 1000);
  RX(l, tel(1), 2000);  // esta no trae el TLV
  uint8_t fw[3] = {0, 0, 0};
  TEST_ASSERT_TRUE(l.fw_version(fw));
  TEST_ASSERT_EQUAL_UINT8(1, fw[0]);
  TEST_ASSERT_EQUAL_UINT8(2, fw[1]);
  TEST_ASSERT_EQUAL_UINT8(3, fw[2]);
}

// =====================================================================
// 11. Robustez: uso al azar durante mucho tiempo (corre con ASan/UBSan)
// =====================================================================
static uint32_t lcg_state = 424242;
static uint32_t rnd32(void) {
  lcg_state = lcg_state * 1664525u + 1013904223u;
  return lcg_state;
}

static void test_random_usage_never_breaks_invariants(void) {
  CollarLink l;
  uint32_t now = 0xFFFF0000u;  // arranca cerca de la vuelta de millis()
  uint16_t seq = 0;
  for (int i = 0; i < 100000; ++i) {
    now += rnd32() % 70000u;
    switch (rnd32() % 5) {
      case 0: {
        seq = static_cast<uint16_t>(seq + 1 + (rnd32() % 3));
        Telemetry t = tel(seq, static_cast<uint8_t>(rnd32()));
        t.lat_e6 = static_cast<int32_t>(rnd32());
        t.lon_e6 = static_cast<int32_t>(rnd32());
        l.on_telemetry(t, static_cast<int8_t>(rnd32()), static_cast<int8_t>(rnd32()), now);
        break;
      }
      case 1: l.on_ack(-90, 5, now); break;
      case 2: l.poll(now); break;
      case 3: l.set_report_interval_s(static_cast<uint16_t>(rnd32() % 4000)); break;
      default: (void)l.seconds_since_data(now); break;
    }
    TEST_ASSERT_TRUE(l.offline_timeout_s() >= kOfflineMinS);
    TEST_ASSERT_TRUE(l.offline_timeout_s() <= 7230);
  }
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_initial_state);
  RUN_TEST(test_first_telemetry_is_accepted);
  RUN_TEST(test_second_telemetry_does_not_report_online_change);
  RUN_TEST(test_duplicate_is_rejected_but_proves_life);
  RUN_TEST(test_history_remembers_only_last_four);
  RUN_TEST(test_reboot_flag_clears_history);
  RUN_TEST(test_without_reboot_flag_same_seq_is_duplicate);
  RUN_TEST(test_reboot_does_not_count_lost_frames);
  RUN_TEST(test_reboot_forgets_report_interval);
  RUN_TEST(test_lost_frames_are_counted);
  RUN_TEST(test_seq_wraparound_is_not_a_loss);
  RUN_TEST(test_out_of_order_is_counted_and_accepted);
  RUN_TEST(test_implausible_data_is_dropped_but_link_is_alive);
  RUN_TEST(test_out_of_range_latitude_is_dropped);
  RUN_TEST(test_offline_after_60s_when_interval_unknown);
  RUN_TEST(test_offline_timeout_follows_interval);
  RUN_TEST(test_offline_timeout_formula_edges);
  RUN_TEST(test_invalid_interval_is_ignored);
  RUN_TEST(test_power_save_collar_gets_longer_timeout_when_interval_unknown);
  RUN_TEST(test_comes_back_online_with_telemetry_or_ack);
  RUN_TEST(test_ack_alone_makes_collar_online_without_data);
  RUN_TEST(test_millis_wraparound);
  RUN_TEST(test_seconds_since_data);
  RUN_TEST(test_stale_data_stays_unknown_and_recovers);
  RUN_TEST(test_fw_version_is_kept_across_telemetry_without_tlv);
  RUN_TEST(test_random_usage_never_breaks_invariants);
  return UNITY_END();
}
