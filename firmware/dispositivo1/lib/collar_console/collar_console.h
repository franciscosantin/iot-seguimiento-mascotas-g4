// Consola de desarrollo del collar (solo en la simulacion con monitor serie): arma lineas
// de texto y las interpreta. Hace el papel de la unidad para probar el collar a mano.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ob {

constexpr size_t kConsoleLineMax = 96;
constexpr uint8_t kConsoleRxMax = 32;

// ---- Armado de lineas: una linea mas larga que el tope se descarta entera ----
class ConsoleLine {
 public:
  enum Result : uint8_t { Pending, Complete, TooLong };

  ConsoleLine();
  Result push(char c);
  const char* text() const { return buf_; }

 private:
  char buf_[kConsoleLineMax + 1];
  uint8_t n_;
  bool overflow_;
  bool done_;
};

// ---- Comandos ----
//   help | status | find <s> | interval <s> | req | <trama en hexadecimal>
enum class ConsoleKind : uint8_t { Empty, Help, Status, Find, Interval, Request, Rx, Invalid };

struct ConsoleCommand {
  ConsoleKind kind;
  uint16_t value;               // segundos de find / interval
  uint8_t bytes[kConsoleRxMax]; // bytes de la trama
  uint8_t n;
};

ConsoleCommand collar_console_parse(const char* line);

}  // namespace ob
