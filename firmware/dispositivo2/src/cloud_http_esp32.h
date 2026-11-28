// HttpEsp32: IHttp sobre WiFi + HTTPS del ESP32. SOLO para la simulacion (CLOUD_SIM=1).
//
// El trabajo lento (conectar WiFi, TLS, esperar al servidor) corre en una TAREA aparte de
// FreeRTOS, para que loop() siga atendiendo la radio y alimentando al watchdog pase lo que pase.
// Un pedido a la vez; con tiempos limite cortos para que una red colgada no deje la tarea trabada.
#pragma once

#include "config.h"

#if CLOUD_SIM

#include <stddef.h>
#include <stdint.h>

#include "http.h"

class HttpEsp32 : public ob::IHttp {
 public:
  // Crea la tarea y empieza a conectar el WiFi (Wokwi-GUEST). No bloquea.
  void begin();

  // El token vive SOLO aca (RAM). Un string vacio lo borra.
  void set_token(const char* token);
  bool has_token() const { return token_[0] != '\0'; }

  // Hora Unix UTC por NTP, 0 si todavia no se sabe.
  uint32_t unix_time() const;
  bool wifi_connected() const;

  bool start(ob::HttpMethod method, const char* path, const char* body) override;
  bool poll(int* status, char* resp, size_t cap) override;

 private:
  static void task_entry(void* self);
  void run();
  void do_request();

  static constexpr size_t kPathMax = 112;
  static constexpr size_t kBodyMax = 400;
  static constexpr size_t kRespMax = 512;
  static constexpr size_t kTokenMax = 640;

  // 0 libre, 1 pedido pendiente, 2 en curso, 3 terminado (esperando que poll() lo retire)
  volatile uint8_t state_ = 0;
  ob::HttpMethod method_ = ob::HttpMethod::Get;
  char path_[kPathMax] = {0};
  char body_[kBodyMax] = {0};
  char resp_[kRespMax] = {0};
  volatile int status_ = 0;
  char token_[kTokenMax + 1] = {0};
  bool ntp_started_ = false;
};

#endif  // CLOUD_SIM
