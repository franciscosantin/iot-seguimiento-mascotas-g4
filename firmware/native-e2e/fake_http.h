// Dobles de la nube para el harness. Copia propia: firmware/dispositivo2 queda intacto.
// Sin URL base, sin token y sin sockets: IHttp solo ve path/body y una respuesta programada.
#pragma once

#include <stdint.h>
#include <string.h>

#include <string>
#include <utility>
#include <vector>

#include "cloud_bridge.h"
#include "dev_host.h"

namespace ob {
namespace native_e2e {

struct HttpCall {
  HttpMethod method;
  std::string path;
  std::string body;
  uint32_t at_ms;  // reloj simulado al iniciar el pedido
  int status;      // 0 mientras esta en vuelo, codigo HTTP al responder
};

// Responde con lo que se programe; cada pedido tarda `latency` llamadas a poll().
class FakeHttp : public IHttp {
 public:
  std::vector<HttpCall> calls;
  std::vector<std::pair<int, std::string> > script;  // ultima respuesta se repite por defecto
  int latency = 0;
  bool sticky = true;
  bool busy = false;
  int wait = 0;
  uint32_t clock_ms = 0;  // lo pone el escenario antes de cada vuelta simulada
  std::pair<int, std::string> cur;

 private:
  size_t active_ = 0;

 public:
  bool start(HttpMethod method, const char* path, const char* body) override {
    if (busy) return false;
    HttpCall c = {method, path != nullptr ? path : "", body != nullptr ? body : "", clock_ms, 0};
    calls.push_back(c);
    active_ = calls.size() - 1;
    cur = script.empty() ? std::make_pair(200, std::string("{}")) : script.front();
    if (!script.empty() && (!sticky || script.size() > 1)) script.erase(script.begin());
    busy = true;
    wait = latency;
    return true;
  }

  bool poll(int* status, char* resp, size_t cap) override {
    if (!busy) return false;
    if (wait-- > 0) return false;
    busy = false;
    calls[active_].status = cur.first;
    *status = cur.first;
    if (cap > 0) {
      strncpy(resp, cur.second.c_str(), cap - 1);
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
