// Configuracion de la unidad. Nada de esto es secreto: la unidad NUNCA habla con
// la nube (solo con el collar por LoRa y con la app por BLE), asi que no hay
// credenciales ni claves en el firmware.
//
// Para cambiar valores sin tocar este archivo (y sin subir cambios locales al
// repositorio) crear `include/config_local.h` y redefinirlos ahi; esta en .gitignore.
#pragma once

#include <stdint.h>

#if __has_include("config_local.h")
#include "config_local.h"
#endif

// ---- Identidad ----
// DEV_ID de la especificacion = (numero_de_grupo << 8) | numero_de_collar.
// Debe ser el mismo que usa el collar con el que se empareja esta unidad.
#ifndef UNIT_GROUP_NUMBER
#define UNIT_GROUP_NUMBER 4
#endif
#ifndef UNIT_COLLAR_NUMBER
#define UNIT_COLLAR_NUMBER 1
#endif
constexpr uint16_t kDevId = static_cast<uint16_t>((UNIT_GROUP_NUMBER << 8) | UNIT_COLLAR_NUMBER);

// ---- Radio simulada por puerto serie (Wokwi): 115200 8N1 segun la especificacion ----
// UART2 del ESP32: RX2 = GPIO16, TX2 = GPIO17. En Wokwi se cruza con el Nano del collar.
#ifndef RADIO_SIM_BAUD
#define RADIO_SIM_BAUD 115200
#endif
#ifndef RADIO_SIM_RX_PIN
#define RADIO_SIM_RX_PIN 16
#endif
#ifndef RADIO_SIM_TX_PIN
#define RADIO_SIM_TX_PIN 17
#endif

// ---- Consola de desarrollo (monitor serie USB) ----
#ifndef CONSOLE_BAUD
#define CONSOLE_BAUD 115200
#endif

// 1 = los comandos tel/reboot/ack/rx pueden inyectar tramas "como si fueran del collar".
// Es SOLO para desarrollo: en una compilacion real (con BLE y radio de verdad) debe ser 0.
#ifndef ALLOW_COLLAR_SIM
#define ALLOW_COLLAR_SIM 1
#endif
