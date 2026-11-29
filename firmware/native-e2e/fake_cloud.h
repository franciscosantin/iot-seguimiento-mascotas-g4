// FakeCloud: doble de la nube para el harness. Copia propia: firmware/dispositivo2 queda intacto.
// Sin URL base, sin token y sin sockets. Valida method/path/body de los tres pedidos del contrato y
// responde con comandos encolados por el escenario.
#pragma once

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <utility>
#include <vector>

#include "cloud_bridge.h"
#include "dev_host.h"

namespace ob {
namespace native_e2e {

// Se definen en main.cpp: cualquier violacion hace fallar el harness, incluso si el escenario
// individual terminara bien (por ejemplo, porque el puente reintenta).
extern int g_contract_violations;
extern bool g_inject_bad_request;

struct HttpCall {
  HttpMethod method;
  std::string path;
  std::string body;
  uint32_t at_ms;  // reloj simulado al iniciar el pedido
  int status;      // 0 mientras esta en vuelo, codigo HTTP al responder
};

class FakeCloud : public IHttp {
 public:
  std::vector<HttpCall> calls;
  std::vector<std::string> commands;    // respuestas encoladas para GET /v1/bridge/commands?wait=0
  std::vector<std::string> violations;  // detalle de cada pedido que rompio el contrato
  uint32_t clock_ms = 0;                // lo pone el escenario antes de cada vuelta simulada
  bool busy = false;

 protected:
  int latency_ = 0;  // util para probar reintentos sin red
  int wait_ = 0;
  size_t active_ = 0;
  std::pair<int, std::string> cur_;

 private:

  static bool has_key(const std::string& s, const char* key) {
    const std::string needle = std::string("\"") + key + "\":";
    return s.find(needle) != std::string::npos;
  }

  static bool has_uint(const std::string& s, const char* key) {
    const std::string needle = std::string("\"") + key + "\":";
    const size_t p = s.find(needle);
    if (p == std::string::npos) return false;
    const size_t first = p + needle.size();
    return first < s.size() && s[first] >= '0' && s[first] <= '9';
  }

  static bool valid_ingest_body(const std::string& b) {
    return b.find("\"dps\":{") != std::string::npos && has_key(b, "location") &&
           has_uint(b, "battery_pct") &&
           (b.find("\"collar_online\":true") != std::string::npos ||
            b.find("\"collar_online\":false") != std::string::npos) &&
           has_key(b, "fw_version") && has_uint(b, "seq") && has_uint(b, "ts");
  }

  static bool valid_ack_body(const std::string& b) {
    if (b == "{\"result\":\"ok\"}") return true;
    const std::string prefix = "{\"result\":\"error\",\"detail\":\"";
    return b.compare(0, prefix.size(), prefix) == 0 && b.size() > prefix.size() + 1 &&
           b[b.size() - 2] == '"' && b[b.size() - 1] == '}';
  }

  static std::string validate(HttpMethod method, const std::string& path, const std::string& body) {
    static const char* kIngest = "/v1/ingest";
    static const char* kPoll = "/v1/bridge/commands?wait=0";
    static const char* kAckPrefix = "/v1/bridge/commands/";

    if (path == kIngest) {
      if (method != HttpMethod::Post) return "ingest debe ser POST";
      if (!valid_ingest_body(body)) return "body de ingest incompleto";
      return "";
    }
    if (path == kPoll) {
      if (method != HttpMethod::Get) return "poll debe ser GET";
      if (!body.empty()) return "poll lleva body";
      return "";
    }
    const size_t prefix_len = strlen(kAckPrefix);
    if (path.compare(0, prefix_len, kAckPrefix) == 0) {
      if (method != HttpMethod::Post) return "ack debe ser POST";
      if (path.size() <= prefix_len + 4 || path.compare(path.size() - 4, 4, "/ack") != 0)
        return "path de ack incompleto";
      const std::string id = path.substr(prefix_len, path.size() - prefix_len - 4);
      if (!cloud_id_is_safe(id.c_str())) return "id de comando inseguro";
      if (!valid_ack_body(body)) return "body de ack invalido";
      return "";
    }
    return "path desconocido";
  }

  std::pair<int, std::string> response_for(const std::string& path) {
    if (path == "/v1/bridge/commands?wait=0" && !commands.empty()) {
      const std::string cmd = commands.front();
      commands.erase(commands.begin());
      return std::make_pair(200, cmd);
    }
    return std::make_pair(200, std::string("{}"));
  }

 public:
  bool start(HttpMethod method, const char* path, const char* body) override {
    if (busy) return false;
    std::string p = path != nullptr ? path : "";
    std::string b = body != nullptr ? body : "";

    // Control negativo: el primer pedido se emite a un path incorrecto a proposito.
    if (g_inject_bad_request) {
      g_inject_bad_request = false;
      p = "/v1/ingest?malformed=1";
    }

    HttpCall c = {method, p, b, clock_ms, 0};
    calls.push_back(c);
    active_ = calls.size() - 1;

    const std::string problem = validate(method, p, b);
    if (!problem.empty()) {
      violations.push_back(problem);
      ++g_contract_violations;
      calls[active_].status = 400;
      printf("CONTRACT VIOLATION call=%u detail=%s\n", static_cast<unsigned>(active_),
             problem.c_str());
      return false;
    }

    cur_ = response_for(p);
    busy = true;
    wait_ = latency_;
    return true;
  }

  bool poll(int* status, char* resp, size_t cap) override {
    if (!busy) return false;
    if (wait_-- > 0) return false;
    busy = false;
    calls[active_].status = cur_.first;
    *status = cur_.first;
    if (cap > 0) {
      strncpy(resp, cur_.second.c_str(), cap - 1);
      resp[cap - 1] = '\0';
    }
    return true;
  }

  size_t count(const char* path_prefix) const {
    size_t n = 0;
    for (size_t i = 0; i < calls.size(); ++i)
      if (calls[i].path.compare(0, strlen(path_prefix), path_prefix) == 0) ++n;
    return n;
  }

  const HttpCall* nth_ingest(size_t n) const {
    for (size_t i = 0; i < calls.size(); ++i)
      if (calls[i].path == "/v1/ingest" && n-- == 0) return &calls[i];
    return nullptr;
  }
};

class FakeOut : public IConsoleOut {
 public:
  std::string all;
  void line(const char* text) override {
    all += text;
    all += "\n";
  }
  bool has(const char* needle) const { return all.find(needle) != std::string::npos; }
};

}  // namespace native_e2e
}  // namespace ob
