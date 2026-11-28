#include "cloud_http_esp32.h"

#if CLOUD_SIM

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <string.h>
#include <time.h>

namespace {
constexpr uint32_t kHttpTimeoutMs = 6000;   // conexion y lectura: una red colgada no traba la tarea
constexpr uint32_t kWifiRetryMs = 10000;
constexpr uint32_t kTaskStack = 12288;       // TLS necesita bastante pila
}  // namespace

void HttpEsp32::begin() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(CLOUD_WIFI_SSID, CLOUD_WIFI_PASS, 6);  // canal 6: lo que usa Wokwi-GUEST
  xTaskCreate(&HttpEsp32::task_entry, "cloud_http", kTaskStack, this, 1, nullptr);
}

void HttpEsp32::set_token(const char* token) {
  token_[0] = '\0';  // primero se invalida: la tarea no usa un token a medio copiar
  if (token == nullptr) return;
  strncpy(token_, token, kTokenMax);
  token_[kTokenMax] = '\0';
}

bool HttpEsp32::wifi_connected() const { return WiFi.status() == WL_CONNECTED; }

uint32_t HttpEsp32::unix_time() const {
  const time_t t = time(nullptr);
  return t > 1700000000 ? static_cast<uint32_t>(t) : 0;  // antes de sincronizar da ~1970
}

bool HttpEsp32::start(ob::HttpMethod method, const char* path, const char* body) {
  if (state_ != 0 || path == nullptr || token_[0] == '\0') return false;
  if (strlen(path) >= kPathMax || (body != nullptr && strlen(body) >= kBodyMax)) return false;
  method_ = method;
  strcpy(path_, path);
  strcpy(body_, body != nullptr ? body : "");
  resp_[0] = '\0';
  status_ = 0;
  __sync_synchronize();
  state_ = 1;  // lo ultimo: la tarea ve el pedido ya completo
  return true;
}

bool HttpEsp32::poll(int* status, char* resp, size_t cap) {
  if (state_ != 3) return false;
  __sync_synchronize();
  *status = status_;
  if (resp != nullptr && cap > 0) {
    strncpy(resp, resp_, cap - 1);
    resp[cap - 1] = '\0';
  }
  state_ = 0;
  return true;
}

void HttpEsp32::task_entry(void* self) {
  static_cast<HttpEsp32*>(self)->run();
  vTaskDelete(nullptr);
}

void HttpEsp32::run() {
  uint32_t last_wifi_try = millis();
  for (;;) {
    if (WiFi.status() != WL_CONNECTED) {
      if (millis() - last_wifi_try > kWifiRetryMs) {  // se reconecta sola si el WiFi se cae
        WiFi.disconnect();
        WiFi.begin(CLOUD_WIFI_SSID, CLOUD_WIFI_PASS, 6);
        last_wifi_try = millis();
      }
    } else if (!ntp_started_) {
      configTime(0, 0, "pool.ntp.org", "time.google.com");
      ntp_started_ = true;
    }
    if (state_ == 1) {
      state_ = 2;
      do_request();
      __sync_synchronize();
      state_ = 3;
    }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

void HttpEsp32::do_request() {
  status_ = 0;
  resp_[0] = '\0';
  if (WiFi.status() != WL_CONNECTED || token_[0] == '\0') return;  // status 0 = "sin red"

  WiFiClientSecure client;
#ifdef CLOUD_CA_CERT
  client.setCACert(CLOUD_CA_CERT);  // lo correcto: validar el servidor (ver README)
#else
  client.setInsecure();  // SOLO simulacion con token de prueba: no valida el certificado
#endif
  client.setTimeout(kHttpTimeoutMs / 1000);

  HTTPClient http;
  http.setConnectTimeout(kHttpTimeoutMs);
  http.setTimeout(kHttpTimeoutMs);
  char url[sizeof(CLOUD_BASE_URL) + kPathMax];
  snprintf(url, sizeof(url), "%s%s", CLOUD_BASE_URL, path_);
  if (!http.begin(client, url)) return;

  char auth[kTokenMax + 8];
  snprintf(auth, sizeof(auth), "Bearer %s", token_);
  http.addHeader("Authorization", auth);
  http.addHeader("Content-Type", "application/json");

  const int code = (method_ == ob::HttpMethod::Get) ? http.GET() : http.POST(reinterpret_cast<uint8_t*>(body_), strlen(body_));
  if (code > 0) {
    if (http.getSize() <= static_cast<int>(kRespMax) * 4) {  // no se baja una respuesta enorme
      const String s = http.getString();
      strncpy(resp_, s.c_str(), kRespMax - 1);
      resp_[kRespMax - 1] = '\0';
    }
    status_ = code;
  }  // code <= 0: error de red/TLS/timeout -> status 0
  http.end();
}

#endif  // CLOUD_SIM
