#include "collar_console.h"

#include <string.h>

namespace ob {

ConsoleLine::ConsoleLine() : n_(0), overflow_(false), done_(false) { buf_[0] = '\0'; }

ConsoleLine::Result ConsoleLine::push(char c) {
  if (done_) {
    n_ = 0;
    done_ = false;
  }
  if (c == '\r' || c == '\n') {
    if (overflow_) {
      overflow_ = false;
      n_ = 0;
      return TooLong;
    }
    if (n_ == 0) return Pending;
    buf_[n_] = '\0';
    done_ = true;
    return Complete;
  }
  if (overflow_) return Pending;
  if (n_ >= kConsoleLineMax) {
    overflow_ = true;
    return Pending;
  }
  buf_[n_++] = c;
  return Pending;
}

namespace {

const char* skip_spaces(const char* p) {
  while (*p == ' ' || *p == '\t') ++p;
  return p;
}

// Si la linea empieza con `word` seguida de espacio o fin, devuelve lo que sigue.
const char* after_word(const char* p, const char* word) {
  const size_t n = strlen(word);
  if (strncmp(p, word, n) != 0) return nullptr;
  if (p[n] != '\0' && p[n] != ' ' && p[n] != '\t') return nullptr;
  return skip_spaces(p + n);
}

// Numero decimal sin signo que ocupa todo el resto de la linea.
bool parse_number(const char* p, uint16_t* out) {
  if (*p < '0' || *p > '9') return false;
  uint32_t v = 0;
  while (*p >= '0' && *p <= '9') {
    v = v * 10 + static_cast<uint32_t>(*p - '0');
    if (v > 0xFFFF) return false;
    ++p;
  }
  if (*skip_spaces(p) != '\0') return false;
  *out = static_cast<uint16_t>(v);
  return true;
}

int hex_digit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

// Pares de digitos hexadecimales, con o sin espacios entre bytes.
bool parse_hex(const char* p, ConsoleCommand* cmd) {
  cmd->n = 0;
  p = skip_spaces(p);
  while (*p != '\0') {
    const int hi = hex_digit(p[0]);
    const int lo = hi < 0 ? -1 : hex_digit(p[1]);
    if (lo < 0 || cmd->n >= kConsoleRxMax) return false;
    cmd->bytes[cmd->n++] = static_cast<uint8_t>((hi << 4) | lo);
    p = skip_spaces(p + 2);
  }
  return cmd->n > 0;
}

}  // namespace

ConsoleCommand collar_console_parse(const char* line) {
  ConsoleCommand cmd;
  memset(&cmd, 0, sizeof(cmd));
  cmd.kind = ConsoleKind::Invalid;

  const char* p = skip_spaces(line);
  const char* arg = nullptr;
  if (*p == '\0') {
    cmd.kind = ConsoleKind::Empty;
  } else if ((arg = after_word(p, "help")) != nullptr) {
    if (*arg == '\0') cmd.kind = ConsoleKind::Help;
  } else if ((arg = after_word(p, "status")) != nullptr) {
    if (*arg == '\0') cmd.kind = ConsoleKind::Status;
  } else if ((arg = after_word(p, "req")) != nullptr) {
    if (*arg == '\0') cmd.kind = ConsoleKind::Request;
  } else if ((arg = after_word(p, "find")) != nullptr) {
    if (parse_number(arg, &cmd.value) && cmd.value <= 0xFF) cmd.kind = ConsoleKind::Find;
  } else if ((arg = after_word(p, "interval")) != nullptr) {
    if (parse_number(arg, &cmd.value)) cmd.kind = ConsoleKind::Interval;
  } else {
    // Una trama se escribe sola; el prefijo rx de la consola de la unidad tambien se acepta.
    arg = after_word(p, "rx");
    if (parse_hex(arg != nullptr ? arg : p, &cmd)) cmd.kind = ConsoleKind::Rx;
  }
  return cmd;
}

}  // namespace ob
