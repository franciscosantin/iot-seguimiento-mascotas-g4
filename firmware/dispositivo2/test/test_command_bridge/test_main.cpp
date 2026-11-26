#include <string.h>
#include <unity.h>

#include "bytes.h"
#include "command_bridge.h"
#include "frame_codec.h"

using namespace ob;

void setUp(void) {}
void tearDown(void) {}

static const uint16_t kDev = 0x0401;

// ---------------------------------------------------------------------------
// "Espia": implementa IBridgeOutput y anota todo lo que el puente pide hacer.
// ---------------------------------------------------------------------------
struct FakeOut : public IBridgeOutput {
  uint8_t frames[64][kMaxFrameLen];
  size_t lens[64];
  int nframes;
  struct AckRec { uint16_t id; uint8_t result; } acks[64];
  int nacks;
  int interval_calls;
  uint16_t last_interval;

  FakeOut() : nframes(0), nacks(0), interval_calls(0), last_interval(0) {
    memset(frames, 0, sizeof(frames));
    memset(lens, 0, sizeof(lens));
    memset(acks, 0, sizeof(acks));
  }
  virtual void send_lora(const uint8_t* f, size_t n) {
    if (nframes < 64) { memcpy(frames[nframes], f, n); lens[nframes] = n; ++nframes; }
  }
  virtual void notify_ble_ack(uint16_t id, uint8_t result) {
    if (nacks < 64) { acks[nacks].id = id; acks[nacks].result = result; ++nacks; }
  }
  virtual void interval_confirmed(uint16_t s) { ++interval_calls; last_interval = s; }
};

static const BridgeContext kCont = {true, 360};   // collar con escucha continua (el de tu grupo)
static const BridgeContext kSave = {false, 360};  // collar en ahorro

static BleCommand cmd(uint16_t id, uint8_t op, uint16_t arg) {
  BleCommand c = {id, op, arg};
  return c;
}

// Decodifica la trama LoRa i-esima que salio y la devuelve como Command.
static Command sent(const FakeOut& o, int i) {
  Frame f;
  TEST_ASSERT_TRUE(i < o.nframes);
  TEST_ASSERT_EQUAL_INT(DecodeStatus::Ok, decode_frame(o.frames[i], o.lens[i], kDev, &f));
  TEST_ASSERT_EQUAL_UINT8(FrameType::Command, f.type);
  return f.command;
}

// ACK real del collar para el comando que salio en la trama i.
static Ack collar_ack(const FakeOut& o, int i, uint8_t result) {
  const Command c = sent(o, i);
  Ack a = {c.cmd_id, c.cmd_code, result};
  return a;
}

// =====================================================================
// 1. LA REGLA CENTRAL: no hay "ok" hasta que el collar confirma
// =====================================================================
static void test_no_ble_ack_until_collar_confirms(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);

  b.submit(cmd(7, kBleOpFindMe, 10), 0);
  TEST_ASSERT_EQUAL_INT(0, out.nacks);  // al recibir la escritura BLE: NADA
  TEST_ASSERT_EQUAL_UINT8(1, b.pending());
  TEST_ASSERT_EQUAL_UINT8(CmdPhase::Pending, b.last().phase);

  // Pasan 3 s con reintentos y el collar sin contestar: todavia NADA.
  for (uint32_t t = 0; t <= 3500; t += 100) b.poll(t, kCont);
  TEST_ASSERT_EQUAL_INT(0, out.nacks);

  // Llega el ACK real: recien ahora la app recibe "ok", una sola vez, con SU cmd_id.
  TEST_ASSERT_TRUE(b.on_lora_ack(collar_ack(out, 0, kAckOk), 3600));
  TEST_ASSERT_EQUAL_INT(1, out.nacks);
  TEST_ASSERT_EQUAL_UINT16(7, out.acks[0].id);
  TEST_ASSERT_EQUAL_UINT8(kBleResultOk, out.acks[0].result);
  TEST_ASSERT_EQUAL_UINT8(0, b.pending());
  TEST_ASSERT_EQUAL_UINT8(CmdPhase::Done, b.last().phase);
  TEST_ASSERT_EQUAL_UINT8(kBleResultOk, b.last().result);
}

// =====================================================================
// 2. Traduccion BLE -> LoRa
// =====================================================================
static void test_find_me_is_translated_to_lora(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  b.submit(cmd(7, kBleOpFindMe, 10), 0);
  b.poll(0, kCont);

  TEST_ASSERT_EQUAL_INT(1, out.nframes);
  const Command c = sent(out, 0);
  TEST_ASSERT_EQUAL_UINT8(kCmdFindMe, c.cmd_code);  // opcode BLE 1 -> CMD_CODE 0x02
  TEST_ASSERT_EQUAL_UINT8(1, c.plen);
  TEST_ASSERT_EQUAL_UINT8(10, c.params[0]);
}

static void test_set_interval_is_translated_to_lora_big_endian(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  b.submit(cmd(9, kBleOpSetInterval, 300), 0);  // 300 = 0x012C
  b.poll(0, kCont);

  const Command c = sent(out, 0);
  TEST_ASSERT_EQUAL_UINT8(kCmdSetInterval, c.cmd_code);  // opcode BLE 2 -> CMD_CODE 0x01
  TEST_ASSERT_EQUAL_UINT8(2, c.plen);
  TEST_ASSERT_EQUAL_HEX8(0x01, c.params[0]);  // big-endian: byte alto primero
  TEST_ASSERT_EQUAL_HEX8(0x2C, c.params[1]);
}

static void test_find_me_zero_stops_the_collar(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  b.submit(cmd(1, kBleOpFindMe, 0), 0);
  b.poll(0, kCont);
  TEST_ASSERT_EQUAL_UINT8(0, sent(out, 0).params[0]);
}

static void test_sent_frame_matches_official_find_me_vector(void) {
  // Con CMD_ID LoRa = 2 y DEV_ID 0x0401 debe salir EXACTAMENTE el vector oficial
  // "FIND_ME 10 s (CMD_ID 2)": AA 55 01 02 0D 04 01 02 02 01 0A 2B 7E
  FakeOut out;
  CommandBridge b(kDev, &out, 2);
  b.submit(cmd(7, kBleOpFindMe, 10), 0);
  b.poll(0, kCont);
  const uint8_t expected[] = {0xAA, 0x55, 0x01, 0x02, 0x0D, 0x04, 0x01, 0x02, 0x02, 0x01, 0x0A, 0x2B, 0x7E};
  TEST_ASSERT_EQUAL_UINT32(sizeof(expected), out.lens[0]);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, out.frames[0], sizeof(expected));
}

// =====================================================================
// 3. Mapeo de resultados del collar
// =====================================================================
static void test_collar_errors_map_to_result_2(void) {
  const uint8_t errors[] = {kAckUnsupported, kAckInvalidParam, kAckFailed};
  for (size_t i = 0; i < sizeof(errors); ++i) {
    FakeOut out;
    CommandBridge b(kDev, &out, 0);
    b.submit(cmd(5, kBleOpFindMe, 10), 0);
    b.poll(0, kCont);
    TEST_ASSERT_TRUE(b.on_lora_ack(collar_ack(out, 0, errors[i]), 100));
    TEST_ASSERT_EQUAL_INT(1, out.nacks);
    TEST_ASSERT_EQUAL_UINT8(kBleResultUnsupported, out.acks[0].result);
    TEST_ASSERT_EQUAL_UINT32(1, b.stats().failed);
  }
}

// =====================================================================
// 4. ACK que no corresponde: se ignora
// =====================================================================
static void test_ack_with_unknown_id_or_wrong_code_is_ignored(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 10);
  b.submit(cmd(7, kBleOpFindMe, 10), 0);
  b.poll(0, kCont);
  const Command c = sent(out, 0);

  Ack wrong_id = {static_cast<uint8_t>(c.cmd_id + 1), c.cmd_code, kAckOk};
  Ack wrong_code = {c.cmd_id, kCmdSetInterval, kAckOk};
  TEST_ASSERT_FALSE(b.on_lora_ack(wrong_id, 100));
  TEST_ASSERT_FALSE(b.on_lora_ack(wrong_code, 100));
  TEST_ASSERT_EQUAL_INT(0, out.nacks);
  TEST_ASSERT_EQUAL_UINT8(1, b.pending());
  TEST_ASSERT_EQUAL_UINT32(2, b.stats().stale_acks);
}

static void test_ack_with_nothing_pending_is_ignored(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  Ack a = {1, kCmdFindMe, kAckOk};
  TEST_ASSERT_FALSE(b.on_lora_ack(a, 0));
  TEST_ASSERT_EQUAL_INT(0, out.nacks);
}

static void test_repeated_ack_confirms_only_once(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  b.submit(cmd(7, kBleOpFindMe, 10), 0);
  b.poll(0, kCont);
  const Ack a = collar_ack(out, 0, kAckOk);
  TEST_ASSERT_TRUE(b.on_lora_ack(a, 100));
  TEST_ASSERT_FALSE(b.on_lora_ack(a, 200));  // el collar reenvio su ACK
  TEST_ASSERT_EQUAL_INT(1, out.nacks);
}

// =====================================================================
// 5. Reintentos y timeout (collar con escucha continua)
// =====================================================================
static void test_retries_repeat_same_cmd_id_then_timeout(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  b.submit(cmd(7, kBleOpFindMe, 10), 0);

  b.poll(0, kCont);
  TEST_ASSERT_EQUAL_INT(1, out.nframes);       // envio inmediato
  b.poll(999, kCont);
  TEST_ASSERT_EQUAL_INT(1, out.nframes);       // todavia no toca el reintento
  b.poll(1000, kCont);
  TEST_ASSERT_EQUAL_INT(2, out.nframes);       // reintento 1
  b.poll(2000, kCont);
  b.poll(3000, kCont);
  TEST_ASSERT_EQUAL_INT(4, out.nframes);       // 1 envio + 3 reintentos
  b.poll(3999, kCont);
  TEST_ASSERT_EQUAL_INT(0, out.nacks);         // aun esperando la ultima respuesta
  b.poll(4000, kCont);

  TEST_ASSERT_EQUAL_INT(4, out.nframes);       // no hay un quinto envio
  TEST_ASSERT_EQUAL_INT(1, out.nacks);
  TEST_ASSERT_EQUAL_UINT16(7, out.acks[0].id);
  TEST_ASSERT_EQUAL_UINT8(kBleResultNoResponse, out.acks[0].result);  // "sin respuesta"
  TEST_ASSERT_EQUAL_UINT8(0, b.pending());
  TEST_ASSERT_EQUAL_UINT32(3, b.stats().retransmissions);
  TEST_ASSERT_EQUAL_UINT32(1, b.stats().timeouts);

  // Los 4 envios son identicos byte a byte (mismo CMD_ID, mismo CRC).
  for (int i = 1; i < 4; ++i) {
    TEST_ASSERT_EQUAL_UINT32(out.lens[0], out.lens[i]);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(out.frames[0], out.frames[i], out.lens[0]);
  }
}

static void test_ack_after_a_retry_stops_further_retries(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  b.submit(cmd(7, kBleOpFindMe, 10), 0);
  b.poll(0, kCont);
  b.poll(1000, kCont);  // se perdio el primer ACK: reintento
  TEST_ASSERT_TRUE(b.on_lora_ack(collar_ack(out, 1, kAckOk), 1200));
  b.poll(2000, kCont);
  b.poll(3000, kCont);
  b.poll(9000, kCont);
  TEST_ASSERT_EQUAL_INT(2, out.nframes);  // no hubo mas envios
  TEST_ASSERT_EQUAL_INT(1, out.nacks);
  TEST_ASSERT_EQUAL_UINT8(kBleResultOk, out.acks[0].result);
}

static void test_late_ack_after_timeout_is_ignored(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  b.submit(cmd(7, kBleOpFindMe, 10), 0);
  for (uint32_t t = 0; t <= 4000; t += 500) b.poll(t, kCont);
  TEST_ASSERT_EQUAL_UINT8(kBleResultNoResponse, out.acks[0].result);
  TEST_ASSERT_FALSE(b.on_lora_ack(collar_ack(out, 0, kAckOk), 4500));
  TEST_ASSERT_EQUAL_INT(1, out.nacks);  // la app no recibe una segunda respuesta contradictoria
}

// =====================================================================
// 6. Rechazos inmediatos (no son confirmaciones)
// =====================================================================
static void test_invalid_commands_are_rejected_immediately(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);

  b.submit(cmd(1, 9, 10), 0);                       // opcode inexistente
  b.submit(cmd(2, kBleOpFindMe, 61), 0);            // fuera de 0..60
  b.submit(cmd(3, kBleOpSetInterval, 4), 0);        // fuera de 5..3600
  b.submit(cmd(4, kBleOpSetInterval, 3601), 0);

  TEST_ASSERT_EQUAL_INT(4, out.nacks);
  for (int i = 0; i < 4; ++i) {
    TEST_ASSERT_EQUAL_UINT16(i + 1, out.acks[i].id);
    TEST_ASSERT_EQUAL_UINT8(kBleResultUnsupported, out.acks[i].result);
  }
  b.poll(0, kCont);
  TEST_ASSERT_EQUAL_INT(0, out.nframes);   // nada se transmitio
  TEST_ASSERT_EQUAL_UINT8(0, b.pending());
  TEST_ASSERT_EQUAL_UINT32(4, b.stats().rejected_invalid);
  TEST_ASSERT_EQUAL_UINT8(CmdPhase::Done, b.last().phase);
}

static void test_boundary_values_are_accepted(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  b.submit(cmd(1, kBleOpFindMe, 60), 0);
  b.submit(cmd(2, kBleOpSetInterval, 5), 0);
  b.submit(cmd(3, kBleOpSetInterval, 3600), 0);
  TEST_ASSERT_EQUAL_INT(0, out.nacks);
  TEST_ASSERT_EQUAL_UINT8(3, b.pending());
}

// =====================================================================
// 7. Cola: capacidad 4, un comando en vuelo, orden FIFO
// =====================================================================
static void test_queue_full_answers_busy(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  for (uint16_t i = 1; i <= 4; ++i) b.submit(cmd(i, kBleOpFindMe, 5), 0);
  TEST_ASSERT_EQUAL_UINT8(4, b.pending());
  TEST_ASSERT_EQUAL_INT(0, out.nacks);

  b.submit(cmd(5, kBleOpFindMe, 5), 0);  // el quinto no entra
  TEST_ASSERT_EQUAL_INT(1, out.nacks);
  TEST_ASSERT_EQUAL_UINT16(5, out.acks[0].id);
  TEST_ASSERT_EQUAL_UINT8(kBleResultBusy, out.acks[0].result);  // "ocupado"
  TEST_ASSERT_EQUAL_UINT8(4, b.pending());
  TEST_ASSERT_EQUAL_UINT32(1, b.stats().rejected_busy);
}

static void test_only_one_command_in_flight_and_fifo_order(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  b.submit(cmd(1, kBleOpFindMe, 11), 0);
  b.submit(cmd(2, kBleOpFindMe, 22), 0);
  b.poll(0, kCont);
  TEST_ASSERT_EQUAL_INT(1, out.nframes);  // solo el primero sale
  TEST_ASSERT_EQUAL_UINT8(11, sent(out, 0).params[0]);

  b.poll(500, kCont);
  TEST_ASSERT_EQUAL_INT(1, out.nframes);  // el segundo espera su turno

  TEST_ASSERT_TRUE(b.on_lora_ack(collar_ack(out, 0, kAckOk), 600));
  TEST_ASSERT_EQUAL_UINT16(1, out.acks[0].id);
  b.poll(600, kCont);
  TEST_ASSERT_EQUAL_INT(2, out.nframes);  // ahora si sale el segundo
  TEST_ASSERT_EQUAL_UINT8(22, sent(out, 1).params[0]);
  TEST_ASSERT_TRUE(sent(out, 1).cmd_id != sent(out, 0).cmd_id);  // otro CMD_ID de LoRa
}

static void test_duplicate_ble_cmd_id_while_pending_is_ignored(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  b.submit(cmd(7, kBleOpFindMe, 10), 0);
  b.submit(cmd(7, kBleOpFindMe, 10), 100);  // la app lo reenvio
  TEST_ASSERT_EQUAL_UINT8(1, b.pending());
  TEST_ASSERT_EQUAL_UINT32(1, b.stats().ignored_duplicates);
  TEST_ASSERT_EQUAL_INT(0, out.nacks);
}

// =====================================================================
// 8. CMD_ID de LoRa: 8 bits, da la vuelta, no pisa uno pendiente
// =====================================================================
static void test_lora_ids_increment_wrap_and_skip_pending(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 254);
  for (uint16_t i = 1; i <= 4; ++i) b.submit(cmd(i, kBleOpFindMe, 5), 0);

  // Se envian de a uno; recorremos los 4 para ver los ids asignados.
  uint8_t ids[4];
  for (int i = 0; i < 4; ++i) {
    b.poll(1000u * i, kCont);
    ids[i] = sent(out, i).cmd_id;
    TEST_ASSERT_TRUE(b.on_lora_ack(collar_ack(out, i, kAckOk), 1000u * i + 10));
  }
  TEST_ASSERT_EQUAL_UINT8(254, ids[0]);
  TEST_ASSERT_EQUAL_UINT8(255, ids[1]);
  TEST_ASSERT_EQUAL_UINT8(0, ids[2]);   // da la vuelta
  TEST_ASSERT_EQUAL_UINT8(1, ids[3]);
}

// =====================================================================
// 9. SET_INTERVAL confirmado actualiza al collar_link
// =====================================================================
static void test_set_interval_confirmation_updates_interval(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  b.submit(cmd(1, kBleOpSetInterval, 150), 0);
  b.poll(0, kCont);
  TEST_ASSERT_EQUAL_INT(0, out.interval_calls);  // todavia no: nadie confirmo
  TEST_ASSERT_TRUE(b.on_lora_ack(collar_ack(out, 0, kAckOk), 100));
  TEST_ASSERT_EQUAL_INT(1, out.interval_calls);
  TEST_ASSERT_EQUAL_UINT16(150, out.last_interval);
}

static void test_failed_or_timed_out_set_interval_does_not_update(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  b.submit(cmd(1, kBleOpSetInterval, 150), 0);
  b.poll(0, kCont);
  TEST_ASSERT_TRUE(b.on_lora_ack(collar_ack(out, 0, kAckInvalidParam), 100));
  TEST_ASSERT_EQUAL_INT(0, out.interval_calls);

  b.submit(cmd(2, kBleOpSetInterval, 200), 200);
  for (uint32_t t = 200; t <= 4300; t += 100) b.poll(t, kCont);
  TEST_ASSERT_EQUAL_UINT8(kBleResultNoResponse, out.acks[1].result);
  TEST_ASSERT_EQUAL_INT(0, out.interval_calls);
}

static void test_find_me_confirmation_does_not_touch_interval(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  b.submit(cmd(1, kBleOpFindMe, 10), 0);
  b.poll(0, kCont);
  b.on_lora_ack(collar_ack(out, 0, kAckOk), 100);
  TEST_ASSERT_EQUAL_INT(0, out.interval_calls);
}

// =====================================================================
// 10. Collar en ahorro: ventana de escucha y timeout largo
// =====================================================================
static void test_power_save_waits_for_window_instead_of_sending(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  b.submit(cmd(7, kBleOpFindMe, 10), 0);
  for (uint32_t t = 0; t < 5000; t += 100) b.poll(t, kSave);
  TEST_ASSERT_EQUAL_INT(0, out.nframes);  // el collar duerme: transmitir seria inutil

  b.on_collar_telemetry(5000, kSave);     // acaba de abrir su ventana
  TEST_ASSERT_EQUAL_INT(1, out.nframes);  // sale de inmediato
  TEST_ASSERT_EQUAL_INT(0, out.nacks);    // y sigue sin haber "ok" hasta el ACK real

  TEST_ASSERT_TRUE(b.on_lora_ack(collar_ack(out, 0, kAckOk), 5100));
  TEST_ASSERT_EQUAL_UINT8(kBleResultOk, out.acks[0].result);
}

static void test_power_save_does_not_time_out_after_a_few_seconds(void) {
  // Este es el falso negativo que hay que evitar: rendirse a los pocos segundos
  // con un collar que simplemente todavia no abrio su ventana.
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  b.submit(cmd(7, kBleOpFindMe, 10), 0);
  for (uint32_t t = 0; t <= 300000; t += 1000) b.poll(t, kSave);
  TEST_ASSERT_EQUAL_INT(0, out.nacks);
  TEST_ASSERT_EQUAL_UINT8(1, b.pending());
}

static void test_power_save_times_out_at_the_window_timeout(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  b.submit(cmd(7, kBleOpFindMe, 10), 1000);
  b.poll(1000 + 359999, kSave);
  TEST_ASSERT_EQUAL_INT(0, out.nacks);
  b.poll(1000 + 360000, kSave);
  TEST_ASSERT_EQUAL_INT(1, out.nacks);
  TEST_ASSERT_EQUAL_UINT8(kBleResultNoResponse, out.acks[0].result);
  TEST_ASSERT_EQUAL_UINT8(0, b.pending());
}

static void test_power_save_retries_next_window_with_same_cmd_id(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  b.submit(cmd(7, kBleOpFindMe, 10), 0);

  b.on_collar_telemetry(10000, kSave);   // ventana 1: sale, pero el ACK se pierde
  TEST_ASSERT_EQUAL_INT(1, out.nframes);
  b.on_collar_telemetry(10100, kSave);   // otra telemetria dentro de la misma ventana: no repite
  TEST_ASSERT_EQUAL_INT(1, out.nframes);
  b.poll(10700, kSave);                  // la ventana se cerro sin ACK

  b.on_collar_telemetry(160000, kSave);  // ventana 2: se reintenta
  TEST_ASSERT_EQUAL_INT(2, out.nframes);
  TEST_ASSERT_EQUAL_UINT32(out.lens[0], out.lens[1]);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(out.frames[0], out.frames[1], out.lens[0]);  // MISMO CMD_ID

  TEST_ASSERT_TRUE(b.on_lora_ack(collar_ack(out, 1, kAckOk), 160100));
  TEST_ASSERT_EQUAL_UINT8(kBleResultOk, out.acks[0].result);
}

static void test_window_timeout_has_a_floor(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  const BridgeContext tiny = {false, 0};  // dato absurdo
  b.submit(cmd(7, kBleOpFindMe, 10), 0);
  b.poll(59999, tiny);
  TEST_ASSERT_EQUAL_INT(0, out.nacks);    // piso de 60 s
  b.poll(60000, tiny);
  TEST_ASSERT_EQUAL_INT(1, out.nacks);
}

static void test_queued_command_timeout_counts_from_when_it_becomes_head(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  const BridgeContext save60 = {false, 60};
  b.submit(cmd(1, kBleOpFindMe, 5), 0);
  b.submit(cmd(2, kBleOpFindMe, 5), 0);

  b.poll(60000, save60);                  // vence el primero
  TEST_ASSERT_EQUAL_INT(1, out.nacks);
  TEST_ASSERT_EQUAL_UINT8(1, b.pending());

  // El segundo tambien esperaba desde t=0, pero NO debe vencer de golpe:
  // todavia no tuvo su oportunidad.
  b.poll(60001, save60);
  b.poll(119999, save60);
  TEST_ASSERT_EQUAL_INT(1, out.nacks);
  b.poll(120000, save60);
  TEST_ASSERT_EQUAL_INT(2, out.nacks);
  TEST_ASSERT_EQUAL_UINT16(2, out.acks[1].id);
}

// =====================================================================
// 11. Estado seguro: nada queda pendiente para siempre
// =====================================================================
static void test_nothing_stays_pending_forever(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  for (uint16_t i = 1; i <= 4; ++i) b.submit(cmd(i, kBleOpFindMe, 5), 0);

  // El collar no contesta jamas. Con escucha continua cada comando termina en 4 s.
  for (uint32_t t = 0; t <= 20000; t += 100) b.poll(t, kCont);

  TEST_ASSERT_EQUAL_UINT8(0, b.pending());
  TEST_ASSERT_EQUAL_INT(4, out.nacks);                       // cada uno recibio una respuesta...
  for (int i = 0; i < 4; ++i) {
    TEST_ASSERT_EQUAL_UINT16(i + 1, out.acks[i].id);         // ...una sola, en orden...
    TEST_ASSERT_EQUAL_UINT8(kBleResultNoResponse, out.acks[i].result);  // ...y es "sin respuesta"
  }
}

static void test_mode_change_cannot_extend_the_deadline_forever(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  b.submit(cmd(1, kBleOpFindMe, 5), 0);
  // El collar alterna entre modos: igual tiene que terminar.
  for (uint32_t t = 0; t <= 61000; t += 500) b.poll(t, ((t / 500) % 2) ? kCont : kSave);
  TEST_ASSERT_EQUAL_UINT8(0, b.pending());
  TEST_ASSERT_EQUAL_INT(1, out.nacks);
}

// =====================================================================
// 12. Reloj que da la vuelta
// =====================================================================
static void test_millis_wraparound_in_retries(void) {
  FakeOut out;
  CommandBridge b(kDev, &out, 0);
  const uint32_t t0 = 0xFFFFFC00u;  // 1024 ms antes de la vuelta
  b.submit(cmd(7, kBleOpFindMe, 10), t0);
  b.poll(t0, kCont);
  b.poll(t0 + 999, kCont);
  TEST_ASSERT_EQUAL_INT(1, out.nframes);
  b.poll(t0 + 1000, kCont);               // cruza el cero de millis()
  TEST_ASSERT_EQUAL_INT(2, out.nframes);
  // El loop real consulta seguido: un paso (un reintento) por consulta.
  b.poll(t0 + 2000, kCont);
  b.poll(t0 + 3000, kCont);
  TEST_ASSERT_EQUAL_INT(4, out.nframes);
  b.poll(t0 + 4000, kCont);
  TEST_ASSERT_EQUAL_INT(1, out.nacks);
}

// =====================================================================
// 13. Robustez: uso al azar durante mucho tiempo (corre con ASan/UBSan)
// =====================================================================
static uint32_t lcg_state = 20240601;
static uint32_t rnd32(void) {
  lcg_state = lcg_state * 1664525u + 1013904223u;
  return lcg_state;
}

struct CountingOut : public IBridgeOutput {
  uint32_t sent_frames, acks, intervals;
  uint8_t last_lora_id, last_lora_code;
  CountingOut() : sent_frames(0), acks(0), intervals(0), last_lora_id(0), last_lora_code(0) {}
  virtual void send_lora(const uint8_t* f, size_t n) {
    ++sent_frames;
    Frame fr;
    if (decode_frame(f, n, kDev, &fr) == DecodeStatus::Ok) {
      last_lora_id = fr.command.cmd_id;
      last_lora_code = fr.command.cmd_code;
    }
  }
  virtual void notify_ble_ack(uint16_t, uint8_t) { ++acks; }
  virtual void interval_confirmed(uint16_t) { ++intervals; }
};

static void test_random_usage_keeps_invariants(void) {
  CountingOut out;
  CommandBridge b(kDev, &out, static_cast<uint8_t>(rnd32()));
  uint32_t now = 0xFFFF0000u;
  uint16_t next_id = 1;
  for (int i = 0; i < 100000; ++i) {
    now += rnd32() % 1500u;
    BridgeContext ctx;
    ctx.continuous_listen = (rnd32() & 1) != 0;
    ctx.window_timeout_s = rnd32() % 400u;
    switch (rnd32() % 5) {
      case 0:
        b.submit(cmd(next_id++, static_cast<uint8_t>(rnd32() % 4), static_cast<uint16_t>(rnd32() % 4000u)), now);
        break;
      case 1: {
        Ack a = {out.last_lora_id, out.last_lora_code, static_cast<uint8_t>(rnd32() % 5)};
        b.on_lora_ack(a, now);
        break;
      }
      case 2: b.on_collar_telemetry(now, ctx); break;
      default: b.poll(now, ctx); break;
    }
    TEST_ASSERT_TRUE(b.pending() <= kBridgeQueueSize);
    // Nunca se responde mas veces de las que se pidio.
    TEST_ASSERT_TRUE(out.acks <= b.stats().submitted);
  }

  // Sin mas eventos, todo lo pendiente termina solo (maximo 4 x 60 s con el piso del timeout).
  const BridgeContext drain = {true, 60};
  for (uint32_t k = 0; k < 600 && b.pending() > 0; ++k) {
    now += 500;
    b.poll(now, drain);
  }
  TEST_ASSERT_EQUAL_UINT8(0, b.pending());
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_no_ble_ack_until_collar_confirms);
  RUN_TEST(test_find_me_is_translated_to_lora);
  RUN_TEST(test_set_interval_is_translated_to_lora_big_endian);
  RUN_TEST(test_find_me_zero_stops_the_collar);
  RUN_TEST(test_sent_frame_matches_official_find_me_vector);
  RUN_TEST(test_collar_errors_map_to_result_2);
  RUN_TEST(test_ack_with_unknown_id_or_wrong_code_is_ignored);
  RUN_TEST(test_ack_with_nothing_pending_is_ignored);
  RUN_TEST(test_repeated_ack_confirms_only_once);
  RUN_TEST(test_retries_repeat_same_cmd_id_then_timeout);
  RUN_TEST(test_ack_after_a_retry_stops_further_retries);
  RUN_TEST(test_late_ack_after_timeout_is_ignored);
  RUN_TEST(test_invalid_commands_are_rejected_immediately);
  RUN_TEST(test_boundary_values_are_accepted);
  RUN_TEST(test_queue_full_answers_busy);
  RUN_TEST(test_only_one_command_in_flight_and_fifo_order);
  RUN_TEST(test_duplicate_ble_cmd_id_while_pending_is_ignored);
  RUN_TEST(test_lora_ids_increment_wrap_and_skip_pending);
  RUN_TEST(test_set_interval_confirmation_updates_interval);
  RUN_TEST(test_failed_or_timed_out_set_interval_does_not_update);
  RUN_TEST(test_find_me_confirmation_does_not_touch_interval);
  RUN_TEST(test_power_save_waits_for_window_instead_of_sending);
  RUN_TEST(test_power_save_does_not_time_out_after_a_few_seconds);
  RUN_TEST(test_power_save_times_out_at_the_window_timeout);
  RUN_TEST(test_power_save_retries_next_window_with_same_cmd_id);
  RUN_TEST(test_window_timeout_has_a_floor);
  RUN_TEST(test_queued_command_timeout_counts_from_when_it_becomes_head);
  RUN_TEST(test_nothing_stays_pending_forever);
  RUN_TEST(test_mode_change_cannot_extend_the_deadline_forever);
  RUN_TEST(test_millis_wraparound_in_retries);
  RUN_TEST(test_random_usage_keeps_invariants);
  return UNITY_END();
}
