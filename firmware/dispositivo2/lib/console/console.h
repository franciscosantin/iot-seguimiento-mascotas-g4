// Consola de desarrollo: permite "manejar" la unidad por TEXTO desde el monitor
// serie. Existe porque Wokwi NO simula Bluetooth: sin esto no habria forma de
// ver la unidad hablando con una "app" ni de probarla sin collar.
//
//   Simula la APP (BleSim):    connect, disconnect, find N, interval N, cmd ID OP ARG
//   Simula el COLLAR (radio):  tel SEQ FIX BAT, reboot SEQ, ack ID CODE RESULT, rx HEX...
//   Informa:                   status, help
//
// Esta capa es logica pura (sin Arduino): parsea una linea de texto y da formato
// legible a lo que la unidad publica. La entrada es NO CONFIABLE (viene de un
// puerto serie): largo y numeros se validan, y nada puede desbordar un buffer.
//
// OJO: los comandos del collar simulado son para DESARROLLO. En una compilacion de
// produccion se desactivan (ENABLE_DEV_CONSOLE en config.h).
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ble_codec.h"
#include "frame_codec.h"

namespace ob {

// Largo maximo de una linea (lo aplica quien lee el puerto). Tiene que alcanzar para `rx` con una trama
// de kMaxFrameLen (64) bytes escrita con espacios: 3 + 64*3 - 1 = 194 caracteres.
constexpr size_t kConsoleMaxLine = 200;

enum class ConsoleKind : uint8_t {
  None,           // linea vacia
  Invalid,        // no se entendio: ver `error`
  Help,
  Status,
  Connect,        // la app se conecta
  Disconnect,
  FindMe,         // n[0] = segundos
  SetInterval,    // n[0] = segundos
  RawCommand,     // n[0] = cmd_id, n[1] = opcode, n[2] = arg (para probar entradas invalidas)
  CollarTelemetry,  // n[0] = seq, n[1] = fix (0..2), n[2] = bateria (0..100 o 255)
  CollarReboot,     // n[0] = seq (primera trama de una tanda de reinicio, con FW_VERSION)
  CollarAck,        // n[0] = cmd_id, n[1] = cmd_code, n[2] = result
  RawFrame,         // bytes[0..len) tal cual, como si llegaran por la radio
};

struct ConsoleCmd {
  ConsoleKind kind;
  uint32_t n[3];
  uint8_t bytes[kMaxFrameLen];
  size_t len;
  const char* error;  // solo si kind == Invalid (texto fijo, no se libera)
};

// Interpreta una linea terminada en '\0' (admite \r\n al final). Siempre devuelve
// un `kind` y deja `out` completo. find/interval NO limitan el rango a proposito:
// la app real puede mandar cualquier cosa y la unidad debe rechazarla ella.
ConsoleKind console_parse(const char* line, ConsoleCmd* out);

// ---- Formato de lo que la unidad publica (de bytes del perfil BLE a texto) ----
// Escriben en `buf` (siempre terminado en '\0') y devuelven el largo escrito.
size_t console_format_location(const uint8_t bytes[kBleLocationLen], char* buf, size_t cap);
size_t console_format_status(const uint8_t bytes[kBleStatusLen], char* buf, size_t cap);
size_t console_format_ack(const uint8_t bytes[kBleAckLen], char* buf, size_t cap);

const char* console_help_text();

// ---- Armado de lineas a partir de caracteres sueltos (puerto serie) ----
// Acumula en un buffer FIJO. Una linea mas larga que kConsoleMaxLine se descarta
// entera (y se avisa una sola vez al llegar su fin): nunca desborda ni se queda
// con la mitad. '\r' y '\n' terminan la linea; las lineas vacias y el segundo
// caracter de un "\r\n" se ignoran; los '\0' sueltos se descartan.
class LineReader {
 public:
  enum Result : uint8_t {
    Pending,   // todavia no hay linea completa
    Complete,  // hay una linea lista: leerla con line() ANTES de seguir alimentando
    TooLong,   // la linea era demasiado larga y se descarto
  };
  LineReader() : buf_(own_), cap_(kConsoleMaxLine), n_(0), overflow_(false), ready_(false) { own_[0] = '\0'; }
  // Con almacenamiento propio del llamador: `storage` debe tener `cap + 1` bytes (el NUL final).
  // Lo usa el puente a la nube, cuyo token es mas largo que una linea normal. No copiar el objeto.
  LineReader(char* storage, size_t cap) : buf_(storage), cap_(cap), n_(0), overflow_(false), ready_(false) {
    buf_[0] = '\0';
  }
  Result push(char c);
  const char* line() const { return buf_; }  // valida solo tras Complete

 private:
  char own_[kConsoleMaxLine + 1];
  char* buf_;
  size_t cap_;
  size_t n_;
  bool overflow_;
  bool ready_;
};

// ---- Collar simulado: arma tramas LoRa validas (DEV_ID configurable) ----
// Collar del Grupo 4: ESCUCHA_CONTINUA = 1, MODO_AHORRO = 0. Con FIX = 0 no hay
// coordenadas; con 1 o 2 es un punto fijo de Buenos Aires. Devuelven el largo, o 0.
size_t dev_collar_telemetry(uint16_t dev_id, uint16_t seq, uint8_t fix, uint8_t battery, bool reboot,
                            uint8_t* out, size_t cap);
size_t dev_collar_ack(uint16_t dev_id, uint8_t cmd_id, uint8_t cmd_code, uint8_t result, uint8_t* out,
                      size_t cap);

}  // namespace ob