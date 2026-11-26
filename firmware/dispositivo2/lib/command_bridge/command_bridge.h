// CommandBridge: lleva los comandos de la app (BLE) al collar (LoRa) y le
// devuelve a la app la VERDAD sobre lo que paso. Es el corazon de la variante
// "Buscar y guiar".
//
//   app --COMMAND(BLE)--> submit() --> cola --> trama LoRa --> collar
//   app <--COMMAND_ACK--- notify_ble_ack() <--- ACK real del collar
//
// REGLA CENTRAL: submit() NUNCA responde "ok". Solo responde de inmediato para
// RECHAZAR (comando invalido: 2, cola llena: 1). El "ok" (0) sale unicamente
// cuando llega el ACK real del collar (on_lora_ack). Si el collar no contesta,
// el comando termina en 3 (sin respuesta): ninguno queda pendiente para siempre.
//
// Logica pura: no transmite ni usa BLE. Pide hacerlo a traves de IBridgeOutput
// y no lee el reloj (recibe `now_ms`, resta uint32 sin signo).
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ble_codec.h"
#include "frame_codec.h"

namespace ob {

// ---- Parametros (especificacion §4 y extension Grupo 4) ----
constexpr uint8_t kBridgeQueueSize = 4;       // comandos pendientes, incluido el que esta en vuelo
constexpr uint8_t kMaxRetries = 3;            // reintentos tras el primer envio
constexpr uint32_t kRetryIntervalMs = 1000;   // entre reintentos (collar con escucha continua)
constexpr uint32_t kWindowAckWaitMs = 700;    // ventana RX del collar en ahorro (500 ms) + margen
constexpr uint32_t kMinWindowTimeoutS = 60;   // piso del timeout para un collar en ahorro

// Lo que el puente necesita para actuar. Lo implementa quien integra las piezas.
class IBridgeOutput {
 public:
  virtual ~IBridgeOutput() {}
  // Transmitir una trama LoRa ya armada (con CRC).
  virtual void send_lora(const uint8_t* frame, size_t len) = 0;
  // Notificar COMMAND_ACK por BLE (la app recibe el cmd_id ORIGINAL).
  virtual void notify_ble_ack(uint16_t ble_cmd_id, uint8_t result) = 0;
  // El collar confirmo SET_INTERVAL: CollarLink debe actualizar su T_offline.
  virtual void interval_confirmed(uint16_t seconds) = 0;
};

// Estado del collar que condiciona como se envia. Lo arma quien integra
// (a partir de CollarLink) y lo pasa en cada llamada.
struct BridgeContext {
  bool continuous_listen;     // ultima telemetria: ESCUCHA_CONTINUA = 1
  uint32_t window_timeout_s;  // cuanto esperar a un collar en ahorro (CollarLink::offline_timeout_s)
};

// Lo que la pantalla de la unidad muestra del ultimo comando.
enum class CmdPhase : uint8_t {
  None,     // todavia no hubo comandos
  Pending,  // en cola o enviado, sin respuesta del collar  -> "Enviando..."
  Done,     // termino; ver `result`                        -> "Confirmado" / "Sin respuesta" / ...
};

struct LastCommand {
  CmdPhase phase;
  uint16_t ble_cmd_id;
  uint8_t opcode;
  uint16_t arg;
  uint8_t result;      // valido si phase == Done (kBleResult*)
  uint32_t changed_ms; // cuando cambio de fase (la UI oculta el mensaje pasado un rato)
};

struct BridgeStats {
  uint32_t submitted;
  uint32_t confirmed;           // terminaron en 0
  uint32_t failed;              // el collar respondio con error (2)
  uint32_t timeouts;            // terminaron en 3
  uint32_t rejected_invalid;    // opcode/rango invalido (2)
  uint32_t rejected_busy;       // cola llena (1)
  uint32_t ignored_duplicates;  // mismo cmd_id BLE ya pendiente
  uint32_t transmissions;
  uint32_t retransmissions;
  uint32_t stale_acks;          // ACK que no corresponde a nada pendiente
};

class CommandBridge {
 public:
  // `first_lora_cmd_id`: valor inicial del contador de CMD_ID de LoRa. Conviene
  // que sea distinto en cada arranque: el collar recuerda el ultimo CMD_ID y no
  // re-ejecuta uno igual, asi que tras reiniciar la unidad un CMD_ID repetido
  // haria que el collar ignore el comando.
  CommandBridge(uint16_t dev_id, IBridgeOutput* out, uint8_t first_lora_cmd_id);

  // Escritura de la app en COMMAND, ya decodificada (largo exacto verificado).
  void submit(const BleCommand& c, uint32_t now_ms);

  // ACK real del collar (ya paso decode_frame). Devuelve true si correspondia
  // al comando en vuelo.
  bool on_lora_ack(const Ack& a, uint32_t now_ms);

  // Llegó una telemetria del collar: si esta en ahorro, acaba de abrir su
  // ventana de escucha. Se transmite el comando pendiente de inmediato.
  void on_collar_telemetry(uint32_t now_ms, const BridgeContext& ctx);

  // Llamar en cada vuelta del loop(): reintentos y timeouts.
  void poll(uint32_t now_ms, const BridgeContext& ctx);

  // Reserva un CMD_ID de LoRa para un comando que la unidad envia POR SU CUENTA
  // (por ejemplo REQUEST_TELEMETRY): sale del mismo contador, asi no se repite
  // con los de la app.
  uint8_t reserve_lora_id() { return alloc_lora_id(); }

  uint8_t pending() const { return count_; }
  const LastCommand& last() const { return last_; }
  const BridgeStats& stats() const { return stats_; }

 private:
  enum EntryState : uint8_t { kQueued, kSent };

  struct Entry {
    uint16_t ble_cmd_id;
    uint8_t opcode;
    uint16_t arg;
    uint8_t lora_cmd_id;
    uint8_t lora_code;
    uint8_t plen;
    uint8_t params[2];
    EntryState state;
    uint8_t attempts;    // transmisiones realizadas
    uint32_t start_ms;   // desde cuando es el primero de la cola (para el timeout)
    uint32_t last_tx_ms;
  };

  void reject(const BleCommand& c, uint8_t result, uint32_t now_ms);
  void transmit(Entry* e, uint32_t now_ms);
  void finish_head(uint8_t result, uint32_t now_ms);
  void start_head(uint32_t now_ms);
  uint8_t alloc_lora_id();
  bool lora_id_in_use(uint8_t id) const;

  uint16_t dev_id_;
  IBridgeOutput* out_;
  uint8_t next_lora_id_;

  Entry q_[kBridgeQueueSize];
  uint8_t count_;

  LastCommand last_;
  BridgeStats stats_;
};

}  // namespace ob
