// IHttp: lo unico que el puente a la nube necesita de la red.
//
// Es ASINCRONA a proposito: un pedido HTTPS por WiFi puede tardar segundos (o colgarse), y la
// unidad no puede dejar de atender la radio ni alimentar al watchdog mientras tanto. El puente
// hace start() y despues pregunta poll() en cada vuelta; quien implementa (en la placa, una tarea
// aparte) hace el trabajo lento sin bloquear el loop().
//
// La URL base y el TOKEN viven dentro de la implementacion: esta logica nunca los ve, asi que
// no puede imprimirlos ni guardarlos por error (requisito de secretos).
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ob {

enum class HttpMethod : uint8_t { Get, Post };

class IHttp {
 public:
  virtual ~IHttp() {}

  // Inicia un pedido a `path` (ej. "/v1/ingest"). Copia `path` y `body`. false si ya hay uno en curso.
  virtual bool start(HttpMethod method, const char* path, const char* body) = 0;

  // true cuando el pedido en curso termino (y deja libre la capa para otro). `status` es el codigo
  // HTTP, o 0 si no hubo respuesta (sin red, timeout, TLS). La respuesta se copia a `resp`
  // truncada y terminada en NUL. false mientras siga en curso (o si no hay ninguno).
  virtual bool poll(int* status, char* resp, size_t cap) = 0;
};

}  // namespace ob
