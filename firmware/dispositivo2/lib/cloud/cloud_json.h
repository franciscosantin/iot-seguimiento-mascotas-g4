// JSON minimo para hablar con Ovenbird desde el puente simulado. Logica PURA (sin Arduino).
//
// Por que a mano y no una libreria JSON: el ESP32 tiene memoria de sobra, pero aca el JSON que
// ARMAMOS tiene forma fija (un reporte, un ack) y el que RECIBIMOS es una entrada NO CONFIABLE
// de la que solo necesitamos 3 campos. Un buscador acotado, sin memoria dinamica y que nunca
// escribe fuera de sus buffers, es mas facil de auditar que un parser general.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ble_codec.h"

namespace ob {

constexpr size_t kCloudIdMax = 40;  // largo maximo (con NUL) del id de un comando de la nube

// ---- Unidad -> nube ----
// Arma {"reports":[{"seq":..,"ts":..,"dps":{...}}]} con lo que la unidad publicaria por BLE.
// `loc`/`st` pueden ser null (no se manda ese dato). `ts` 0 = se omite. Devuelve el largo, o 0 si
// no entra en `cap` (nunca se escribe de mas).
size_t cloud_build_report(const BleLocation* loc, const BleStatus* st, const char* fw_version, uint32_t seq,
                          uint32_t ts, char* out, size_t cap);

// Arma {"result":"ok"} o {"result":"error","detail":"..."}. `detail` es texto fijo nuestro.
size_t cloud_build_ack(bool ok, const char* detail, char* out, size_t cap);

// ---- Nube -> unidad (ENTRADA NO CONFIABLE) ----
struct CloudCommand {
  char id[kCloudIdMax];  // id del comando en la nube (va en la URL del ack)
  uint8_t opcode;        // opcode BLE (kBleOpFindMe / kBleOpSetInterval); 0 si no se entendio
  uint16_t arg;          // segundos
};

enum class CloudParse : uint8_t {
  NoCommand,    // la respuesta no trae comandos
  Command,      // `out` listo para enviar a la unidad
  Unsupported,  // hay comando (id valido) pero no es find_me ni report_interval_s: contestarle error
  Malformed,    // id ausente, demasiado largo o con caracteres raros: se ignora
};

// Mira el PRIMER comando de la respuesta de GET /v1/bridge/commands.
// SUPUESTO (la documentacion no declara el esquema): el comando trae "id" (o "commandId") y sus
// puntos de datos en "dps", p. ej. {"commands":[{"id":"abc","dps":{"find_me":10}}]}.
CloudParse cloud_parse_command(const char* json, CloudCommand* out);

// El id se pega en una URL: solo letras, numeros y - _ . :  (nada de / ? # espacios).
bool cloud_id_is_safe(const char* id);

}  // namespace ob
