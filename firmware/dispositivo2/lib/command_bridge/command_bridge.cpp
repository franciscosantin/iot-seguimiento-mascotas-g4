#include "command_bridge.h"

#include <string.h>

#include "bytes.h"

namespace ob {

CommandBridge::CommandBridge(uint16_t dev_id, IBridgeOutput* out, uint8_t first_lora_cmd_id)
    : dev_id_(dev_id), out_(out), next_lora_id_(first_lora_cmd_id), count_(0) {
  memset(q_, 0, sizeof(q_));
  memset(&last_, 0, sizeof(last_));
  last_.phase = CmdPhase::None;
  memset(&stats_, 0, sizeof(stats_));
}

// ---------------------------------------------------------------------------
// Identificadores
// ---------------------------------------------------------------------------
bool CommandBridge::lora_id_in_use(uint8_t id) const {
  for (uint8_t i = 0; i < count_; ++i) {
    if (q_[i].lora_cmd_id == id) return true;
  }
  return false;
}

// CMD_ID de LoRa es de 8 bits (256 valores) y da la vuelta: se elige el
// proximo que no tenga un comando pendiente, para no pisar uno en vuelo.
uint8_t CommandBridge::alloc_lora_id() {
  for (int i = 0; i < 256; ++i) {
    const uint8_t id = next_lora_id_++;
    if (!lora_id_in_use(id)) return id;
  }
  return next_lora_id_++;  // inalcanzable: la cola tiene solo 4 lugares
}

// ---------------------------------------------------------------------------
// Entrada desde BLE
// ---------------------------------------------------------------------------
void CommandBridge::reject(const BleCommand& c, uint8_t result, uint32_t now_ms) {
  last_.phase = CmdPhase::Done;
  last_.ble_cmd_id = c.cmd_id;
  last_.opcode = c.opcode;
  last_.arg = c.arg;
  last_.result = result;
  last_.changed_ms = now_ms;
  out_->notify_ble_ack(c.cmd_id, result);  // rechazo inmediato: NO es una confirmacion
}

void CommandBridge::submit(const BleCommand& c, uint32_t now_ms) {
  ++stats_.submitted;

  // La app reenvio un comando que sigue pendiente: se ignora, ya se le contestara.
  for (uint8_t i = 0; i < count_; ++i) {
    if (q_[i].ble_cmd_id == c.cmd_id) {
      ++stats_.ignored_duplicates;
      return;
    }
  }

  // Entrada no confiable: opcode y rango se validan antes de hacer nada.
  const uint8_t verdict = ble_validate_command(c);
  if (verdict != kBleResultOk) {
    ++stats_.rejected_invalid;
    reject(c, verdict, now_ms);
    return;
  }

  if (count_ >= kBridgeQueueSize) {
    ++stats_.rejected_busy;
    reject(c, kBleResultBusy, now_ms);
    return;
  }

  // Traduccion BLE -> LoRa: opcodes INVERTIDOS y parametros en big-endian.
  Entry e;
  memset(&e, 0, sizeof(e));
  e.ble_cmd_id = c.cmd_id;
  e.opcode = c.opcode;
  e.arg = c.arg;
  e.lora_cmd_id = alloc_lora_id();
  e.state = kQueued;
  if (c.opcode == kBleOpFindMe) {
    e.lora_code = kCmdFindMe;
    e.plen = 1;
    e.params[0] = static_cast<uint8_t>(c.arg);
  } else {  // kBleOpSetInterval (ble_validate_command ya descarto cualquier otro)
    e.lora_code = kCmdSetInterval;
    e.plen = 2;
    wr_be16(e.params, c.arg);
  }

  q_[count_++] = e;
  if (count_ == 1) start_head(now_ms);

  last_.phase = CmdPhase::Pending;
  last_.ble_cmd_id = c.cmd_id;
  last_.opcode = c.opcode;
  last_.arg = c.arg;
  last_.result = 0;
  last_.changed_ms = now_ms;
  // OJO: aca NO se notifica nada a la app. El resultado llega con el ACK real.
}

// ---------------------------------------------------------------------------
// Envio, reintentos y timeouts
// ---------------------------------------------------------------------------
void CommandBridge::start_head(uint32_t now_ms) {
  // El timeout de un comando cuenta desde que pasa a ser el primero de la cola,
  // no desde que la app lo escribio: asi uno que espero su turno no vence sin
  // haber tenido nunca oportunidad de enviarse.
  q_[0].start_ms = now_ms;
}

void CommandBridge::transmit(Entry* e, uint32_t now_ms) {
  Command c;
  memset(&c, 0, sizeof(c));
  c.cmd_id = e->lora_cmd_id;  // los reintentos REPITEN el mismo CMD_ID (el collar es idempotente)
  c.cmd_code = e->lora_code;
  c.plen = e->plen;
  memcpy(c.params, e->params, e->plen);

  uint8_t buf[kMaxFrameLen];
  const size_t n = encode_command(dev_id_, c, buf, sizeof(buf));
  if (n > 0) out_->send_lora(buf, n);

  ++e->attempts;
  e->last_tx_ms = now_ms;
  e->state = kSent;
  ++stats_.transmissions;
  if (e->attempts > 1) ++stats_.retransmissions;
}

void CommandBridge::finish_head(uint8_t result, uint32_t now_ms) {
  const Entry e = q_[0];
  for (uint8_t i = 1; i < count_; ++i) q_[i - 1] = q_[i];
  --count_;
  if (count_ > 0) start_head(now_ms);

  if (last_.phase == CmdPhase::Pending && last_.ble_cmd_id == e.ble_cmd_id) {
    last_.phase = CmdPhase::Done;
    last_.result = result;
    last_.changed_ms = now_ms;
  }
  if (e.opcode == kBleOpSetInterval && result == kBleResultOk) {
    out_->interval_confirmed(e.arg);
  }
  out_->notify_ble_ack(e.ble_cmd_id, result);
}

void CommandBridge::poll(uint32_t now_ms, const BridgeContext& ctx) {
  if (count_ == 0) return;
  Entry& h = q_[0];

  // Tope duro: pase lo que pase, un comando no puede quedar pendiente para siempre.
  const uint32_t window_s =
      (ctx.window_timeout_s < kMinWindowTimeoutS) ? kMinWindowTimeoutS : ctx.window_timeout_s;
  if (now_ms - h.start_ms >= window_s * 1000u) {
    ++stats_.timeouts;
    finish_head(kBleResultNoResponse, now_ms);
    return;
  }

  if (ctx.continuous_listen) {
    // Collar que escucha siempre: enviar ya y reintentar cada 1 s.
    if (h.attempts == 0) {
      transmit(&h, now_ms);
    } else if (now_ms - h.last_tx_ms >= kRetryIntervalMs) {
      if (h.attempts <= kMaxRetries) {
        transmit(&h, now_ms);
      } else {
        ++stats_.timeouts;
        finish_head(kBleResultNoResponse, now_ms);
      }
    }
  } else {
    // Collar en ahorro: solo escucha ~500 ms tras transmitir. Si el envio de
    // esta ventana no obtuvo ACK, el comando espera la proxima (on_collar_telemetry).
    if (h.state == kSent && now_ms - h.last_tx_ms >= kWindowAckWaitMs) {
      h.state = kQueued;
    }
  }
}

void CommandBridge::on_collar_telemetry(uint32_t now_ms, const BridgeContext& ctx) {
  if (count_ == 0 || ctx.continuous_listen) return;
  if (q_[0].state == kQueued) transmit(&q_[0], now_ms);
}

// ---------------------------------------------------------------------------
// ACK real del collar
// ---------------------------------------------------------------------------
bool CommandBridge::on_lora_ack(const Ack& a, uint32_t now_ms) {
  // Solo el comando en vuelo (y que ya se transmitio alguna vez) puede ser confirmado.
  if (count_ == 0 || q_[0].attempts == 0 || q_[0].lora_cmd_id != a.cmd_id ||
      q_[0].lora_code != a.cmd_code) {
    ++stats_.stale_acks;
    return false;
  }

  const uint8_t result = ble_result_from_lora_ack(a.result);
  if (result == kBleResultOk) {
    ++stats_.confirmed;
  } else {
    ++stats_.failed;
  }
  finish_head(result, now_ms);
  return true;
}

}  // namespace ob
