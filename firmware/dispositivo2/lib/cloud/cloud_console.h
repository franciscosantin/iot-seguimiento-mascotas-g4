// Comandos de consola del puente a la nube:  cloud token <TOKEN>  |  cloud off  |  cloud status
//
// El token (bridgeToken del dispositivo de PRUEBA) se escribe en el monitor serie y vive solo en RAM:
// no esta en el codigo ni en el proyecto de Wokwi (que es publico) y se pierde al reiniciar.
// Logica pura: solo interpreta la linea.
#pragma once

#include <stddef.h>

namespace ob {

constexpr size_t kCloudTokenMax = 640;  // un JWT ronda los 300-500 caracteres

enum class CloudCmdKind : unsigned char {
  NotCloud,  // la linea no es para el puente: seguir con la consola normal
  Token,     // `token` valido
  Off,
  Status,
  Invalid,   // era "cloud ..." pero mal escrito: ver `error`
};

struct CloudCmd {
  CloudCmdKind kind;
  char token[kCloudTokenMax + 1];
  const char* error;
};

// `line` termina en '\0' (admite \r\n al final). El token se valida (largo y caracteres de un JWT).
CloudCmdKind cloud_console_parse(const char* line, CloudCmd* out);

}  // namespace ob
