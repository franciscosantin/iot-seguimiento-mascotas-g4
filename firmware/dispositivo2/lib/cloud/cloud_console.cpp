#include "cloud_console.h"

#include <string.h>

namespace ob {

namespace {
bool token_char_ok(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' ||
         c == '-' || c == '~' || c == '+' || c == '/' || c == '=';
}
}  // namespace

CloudCmdKind cloud_console_parse(const char* line, CloudCmd* out) {
  out->kind = CloudCmdKind::NotCloud;
  out->token[0] = '\0';
  out->error = nullptr;
  if (line == nullptr) return out->kind;

  while (*line == ' ' || *line == '\t') ++line;
  if (strncmp(line, "cloud", 5) != 0 || (line[5] != ' ' && line[5] != '\t' && line[5] != '\r' && line[5] != '\n' && line[5] != '\0')) {
    return out->kind;
  }
  const char* p = line + 5;
  while (*p == ' ' || *p == '\t') ++p;

  // palabra
  size_t wl = 0;
  while (p[wl] != '\0' && p[wl] != ' ' && p[wl] != '\t' && p[wl] != '\r' && p[wl] != '\n') ++wl;

  if (wl == 3 && strncmp(p, "off", 3) == 0) {
    out->kind = CloudCmdKind::Off;
  } else if (wl == 6 && strncmp(p, "status", 6) == 0) {
    out->kind = CloudCmdKind::Status;
  } else if (wl == 5 && strncmp(p, "token", 5) == 0) {
    p += 5;
    while (*p == ' ' || *p == '\t') ++p;
    size_t n = 0;
    while (p[n] != '\0' && p[n] != ' ' && p[n] != '\t' && p[n] != '\r' && p[n] != '\n') ++n;
    if (n < 16) {
      out->kind = CloudCmdKind::Invalid;
      out->error = "error: uso: cloud token <bridgeToken>";
    } else if (n > kCloudTokenMax) {
      out->kind = CloudCmdKind::Invalid;
      out->error = "error: token demasiado largo";
    } else {
      for (size_t i = 0; i < n; ++i) {
        if (!token_char_ok(p[i])) {
          out->kind = CloudCmdKind::Invalid;
          out->error = "error: el token tiene caracteres invalidos";
          return out->kind;
        }
      }
      memcpy(out->token, p, n);
      out->token[n] = '\0';
      out->kind = CloudCmdKind::Token;
    }
  } else {
    out->kind = CloudCmdKind::Invalid;
    out->error = "error: uso: cloud token <bridgeToken> | cloud off | cloud status";
  }
  return out->kind;
}

}  // namespace ob
