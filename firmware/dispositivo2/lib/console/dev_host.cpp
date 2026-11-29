#include "dev_host.h"

#include <stdio.h>
#include <string.h>

#include "bytes.h"

namespace ob {

DevHost::DevHost(uint16_t dev_id, RadioSim* radio, BleSim* ble, const Unit* unit, IConsoleOut* out,
                 bool allow_collar_sim)
    : dev_id_(dev_id),
      radio_(radio),
      ble_(ble),
      sup_(nullptr),
      unit_(unit),
      out_(out),
      allow_collar_sim_(allow_collar_sim),
      next_cmd_id_(1),
      seen_location_notifies_(0),
      seen_status_notifies_(0) {}

void DevHost::write_app_command(uint16_t id, uint8_t opcode, uint16_t arg) {
  char msg[96];
  if (!ble_->connected()) {
    say("la app no esta conectada (escribi: connect)");
    return;
  }
  uint8_t w[kBleCommandLen];
  wr_le16(w, id);
  w[2] = opcode;
  wr_le16(w + 3, arg);
  if (!ble_->write_command(w, sizeof(w))) {
    say("la cola de escrituras BLE esta llena");
    return;
  }
  snprintf(msg, sizeof(msg), "app -> COMMAND id=%u opcode=%u arg=%u", static_cast<unsigned>(id),
           static_cast<unsigned>(opcode), static_cast<unsigned>(arg));
  say(msg);
}

void DevHost::feed_radio(const uint8_t* frame, size_t len, const char* what) {
  char msg[96];
  if (len == 0) {
    say("no se pudo armar la trama");
    return;
  }
  const size_t accepted = radio_->feed(frame, len);
  if (accepted < len) {
    say("la radio simulada esta llena: se perdieron bytes");
    return;
  }
  snprintf(msg, sizeof(msg), "collar -> %s (%u bytes por la radio)", what, static_cast<unsigned>(len));
  say(msg);
}

void DevHost::execute(const ConsoleCmd& cmd) {
  char msg[96];
  uint8_t frame[kMaxFrameLen];

  switch (cmd.kind) {
    case ConsoleKind::None:
      break;
    case ConsoleKind::Invalid:
      snprintf(msg, sizeof(msg), "error: %s", cmd.error != nullptr ? cmd.error : "?");
      say(msg);
      break;
    case ConsoleKind::Help:
      say(console_help_text());
      break;
    case ConsoleKind::Status:
      print_status();
      break;
    case ConsoleKind::Connect:
      ble_->set_connected(true);
      say("app conectada");
      break;
    case ConsoleKind::Disconnect:
      ble_->set_connected(false);
      say("app desconectada");
      break;
    case ConsoleKind::FindMe:
      write_app_command(next_cmd_id_++, kBleOpFindMe, static_cast<uint16_t>(cmd.n[0]));
      break;
    case ConsoleKind::SetInterval:
      write_app_command(next_cmd_id_++, kBleOpSetInterval, static_cast<uint16_t>(cmd.n[0]));
      break;
    case ConsoleKind::RawCommand:
      write_app_command(static_cast<uint16_t>(cmd.n[0]), static_cast<uint8_t>(cmd.n[1]),
                        static_cast<uint16_t>(cmd.n[2]));
      break;
    case ConsoleKind::CollarTelemetry:
    case ConsoleKind::CollarReboot:
    case ConsoleKind::CollarAck:
    case ConsoleKind::RawFrame:
      if (!allow_collar_sim_) {
        say("el collar simulado esta desactivado en esta compilacion");
        break;
      }
      if (cmd.kind == ConsoleKind::CollarTelemetry) {
        feed_radio(frame,
                   dev_collar_telemetry(dev_id_, static_cast<uint16_t>(cmd.n[0]), static_cast<uint8_t>(cmd.n[1]),
                                        static_cast<uint8_t>(cmd.n[2]), false, frame, sizeof(frame)),
                   "telemetria");
      } else if (cmd.kind == ConsoleKind::CollarReboot) {
        feed_radio(frame,
                   dev_collar_telemetry(dev_id_, static_cast<uint16_t>(cmd.n[0]), 2, 100, true, frame,
                                        sizeof(frame)),
                   "telemetria de REINICIO");
      } else if (cmd.kind == ConsoleKind::CollarAck) {
        feed_radio(frame,
                   dev_collar_ack(dev_id_, static_cast<uint8_t>(cmd.n[0]), static_cast<uint8_t>(cmd.n[1]),
                                  static_cast<uint8_t>(cmd.n[2]), frame, sizeof(frame)),
                   "ACK");
        if (cmd.n[2] > kAckFailed) {
          say("(resultado fuera de 0-3: el collar simulado no puede emitirlo; usa rx)");
        }
      } else {
        feed_radio(cmd.bytes, cmd.len, "bytes crudos");
      }
      break;
  }
}

void DevHost::describe_sent_frame(const uint8_t* frame, size_t len) {
  Frame f;
  if (decode_frame(frame, len, dev_id_, &f) != DecodeStatus::Ok) return;
  char msg[96];
  if (f.type == FrameType::Command) {
    snprintf(msg, sizeof(msg), "unidad -> collar: COMANDO radio_id=%u codigo=%u (para confirmarlo: ack %u %u 0)",
             static_cast<unsigned>(f.command.cmd_id), static_cast<unsigned>(f.command.cmd_code),
             static_cast<unsigned>(f.command.cmd_id), static_cast<unsigned>(f.command.cmd_code));
    say(msg);
    // Los bytes completos de la trama (hex pegado), para probarla en el collar de otro integrante:
    // con los bytes separados de a dos (como en la especificacion); sirve pegada despues de "rx" en la consola de un collar/unidad con el mismo DEV_ID.
    char hex[3 * kMaxFrameLen + 40];
    size_t n = static_cast<size_t>(snprintf(hex, sizeof(hex), "  trama (hex):"));
    for (size_t i = 0; i < len && n + 4 < sizeof(hex); ++i) {
      n += static_cast<size_t>(snprintf(hex + n, sizeof(hex) - n, " %02X", static_cast<unsigned>(frame[i])));
    }
    say(hex);
  }
}

void DevHost::print_new_notifications() {
  char msg[160];
  if (ble_->location_notifies() != seen_location_notifies_) {
    seen_location_notifies_ = ble_->location_notifies();
    console_format_location(ble_->location_value(), msg, sizeof(msg));
    say(msg);
  }
  if (ble_->status_notifies() != seen_status_notifies_) {
    seen_status_notifies_ = ble_->status_notifies();
    console_format_status(ble_->status_value(), msg, sizeof(msg));
    say(msg);
  }
  uint8_t ack[kBleAckLen];
  while (ble_->take_ack(ack)) {
    console_format_ack(ack, msg, sizeof(msg));
    say(msg);
  }
}

void DevHost::print_status() {
  char msg[200];
  const CollarLink& l = unit_->link();
  const LinkStats& ls = l.stats();
  const BridgeStats& bs = unit_->bridge().stats();
  const UnitStats& us = unit_->stats();

  snprintf(msg, sizeof(msg), "app=%s collar=%s tramas_ok=%lu rechazadas=%lu radio_tx_fallas=%lu",
           ble_->connected() ? "conectada" : "no", l.online() ? "ONLINE" : (l.has_data() ? "OFFLINE" : "sin datos"),
           static_cast<unsigned long>(us.rx_frames), static_cast<unsigned long>(us.rx_rejected),
           static_cast<unsigned long>(us.radio_tx_failed));
  say(msg);
  const StreamStats& ss0 = unit_->stream().stats();
  snprintf(msg, sizeof(msg), "radio_rx: tramas=%lu crc_malo=%lu largo_malo=%lu bytes_descartados=%lu",
           static_cast<unsigned long>(ss0.frames), static_cast<unsigned long>(ss0.bad_crc),
           static_cast<unsigned long>(ss0.bad_len), static_cast<unsigned long>(ss0.dropped_bytes));
  say(msg);
  snprintf(msg, sizeof(msg), "enlace: aceptadas=%lu duplicadas=%lu invalidas=%lu perdidas=%lu desordenadas=%lu reinicios=%lu",
           static_cast<unsigned long>(ls.accepted), static_cast<unsigned long>(ls.duplicates),
           static_cast<unsigned long>(ls.invalid), static_cast<unsigned long>(ls.lost),
           static_cast<unsigned long>(ls.out_of_order), static_cast<unsigned long>(ls.reboot_frames));
  say(msg);
  snprintf(msg, sizeof(msg), "contrato: flags_reservados=%lu reinicio_sin_fw=%lu",
           static_cast<unsigned long>(ls.reserved_flag_frames),
           static_cast<unsigned long>(ls.reboot_without_fw_frames));
  say(msg);
  snprintf(msg, sizeof(msg), "comandos: pendientes=%u confirmados=%lu fallidos=%lu sin_respuesta=%lu rechazados=%lu",
           static_cast<unsigned>(unit_->bridge().pending()), static_cast<unsigned long>(bs.confirmed),
           static_cast<unsigned long>(bs.failed), static_cast<unsigned long>(bs.timeouts),
           static_cast<unsigned long>(bs.rejected_invalid + bs.rejected_busy));
  say(msg);
  if (sup_ != nullptr) {
    const SupervisorStats& ss = sup_->stats();
    // Hasta la primera medicion (cada 10 s) no hay dato: se dice, en vez de mostrar un 0 que parece "sin memoria".
    char heap[16];
    if (ss.min_free_heap == 0xFFFFFFFFu) {
      snprintf(heap, sizeof(heap), "sin_medir");
    } else {
      snprintf(heap, sizeof(heap), "%lu", static_cast<unsigned long>(ss.min_free_heap));
    }
    snprintf(msg, sizeof(msg),
             "supervisor: loops_lentos=%lu max_loop=%lums heap_min=%s radio_recup=%lu reinicios_pedidos=%lu%s",
             static_cast<unsigned long>(ss.slow_loops), static_cast<unsigned long>(ss.max_loop_ms), heap,
             static_cast<unsigned long>(ss.radio_recoveries), static_cast<unsigned long>(ss.restarts_requested),
             sup_->degraded() ? " MODO_DEGRADADO" : "");
    say(msg);
  }
}

}  // namespace ob