// Adaptador IHttp real para el smoke contra Ovenbird Cloud. Codigo del harness: no toca
// firmware/dispositivo2. La URL y el token se leen del entorno en tiempo de ejecucion; nunca se
// imprimen ni se escriben en la evidencia. El orquestador los crea con un emparejamiento descartable.
#pragma once

#include <curl/curl.h>

#include <chrono>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <thread>
#include <utility>

#include "fake_cloud.h"

namespace ob {
namespace native_e2e {

class RealCloud : public FakeCloud {
 public:
  RealCloud() {
    static bool initialized = []() {
      curl_global_init(CURL_GLOBAL_DEFAULT);
      return true;
    }();
    (void)initialized;

    const char* url = getenv("IOT_E2E_CLOUD_URL");
    const char* token = getenv("IOT_E2E_BRIDGE_TOKEN");
    base_ = url != nullptr ? url : "";
    token_ = token != nullptr ? token : "";
    while (!base_.empty() && base_[base_.size() - 1] == '/') base_.erase(base_.size() - 1);
  }

  bool start(HttpMethod method, const char* path, const char* body) override {
    if (busy) return false;
    // FakeCloud::start registra el pedido y valida el contrato; aqui solo se sustituye la respuesta.
    if (!FakeCloud::start(method, path, body)) return false;

    int status = 0;
    std::string response;
    if (base_.empty() || token_.empty()) {
      calls[active_].status = 0;  // configuracion ausente: el puente lo trata como fallo de red
    } else {
      if (method == HttpMethod::Post && path != nullptr && std::string(path) == "/v1/ingest") {
        pace_ingest();
      }
      request(method, path != nullptr ? path : "", body != nullptr ? body : "", &status, &response);
      calls[active_].status = status;
    }
    cur_ = std::make_pair(status, response);
    wait_ = 0;  // respuesta ya lista: poll() la entrega en el proximo tick
    return true;
  }

 private:
  static size_t write_cb(char* ptr, size_t size, size_t nmemb, void* userdata) {
    const size_t n = size * nmemb;
    static_cast<std::string*>(userdata)->append(ptr, n);
    return n;
  }

  // La nube limita a 1 reporte por segundo por dispositivo; el reloj simulado corre mas rapido.
  static void pace_ingest() {
    using Clock = std::chrono::steady_clock;
    static Clock::time_point last;
    const Clock::time_point now = Clock::now();
    if (last.time_since_epoch().count() != 0) {
      const Clock::duration elapsed = now - last;
      const Clock::duration min_gap = std::chrono::milliseconds(1100);
      if (elapsed < min_gap) std::this_thread::sleep_for(min_gap - elapsed);
    }
    last = Clock::now();
  }

  void request(HttpMethod method, const char* path, const char* body, int* status,
               std::string* response) {
    CURL* curl = curl_easy_init();
    if (curl == nullptr) return;

    const std::string url = base_ + path;
    const std::string auth = std::string("Authorization: Bearer ") + token_;
    curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, auth.c_str());
    headers = curl_slist_append(headers, "Content-Type: application/json");

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, &RealCloud::write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, response);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 5L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    if (method == HttpMethod::Post) {
      curl_easy_setopt(curl, CURLOPT_POST, 1L);
      curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body);
      curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(strlen(body)));
    } else {
      curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);
    }

    const CURLcode rc = curl_easy_perform(curl);
    if (rc == CURLE_OK) {
      long code = 0;
      curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
      *status = static_cast<int>(code);
    }
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
  }

  std::string base_;
  std::string token_;
};

}  // namespace native_e2e
}  // namespace ob
