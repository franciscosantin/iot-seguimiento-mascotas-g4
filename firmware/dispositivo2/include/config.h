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

// ---- Hardware real: radio LoRa SX1278 (Ra-01) y Bluetooth ----
// 1 = la unidad usa la radio LoRa y el BLE REALES; 0 = radio simulada por puerto serie (Wokwi) y
// app/collar por consola. Con 1, ALLOW_COLLAR_SIM debe ser 0 (se fuerza abajo).
#ifndef UNIT_REAL_HW
#define UNIT_REAL_HW 0
#endif
// Pines SPI del modulo. SCK/MISO/MOSI son los del bus VSPI por defecto (18/19/23).
// VERIFICAR con el cableado de la placa (Wemos D1 R32: D10=IO5, D2=IO26, D6=IO27).
#ifndef LORA_CS_PIN
#define LORA_CS_PIN 5
#endif
#ifndef LORA_DIO0_PIN
#define LORA_DIO0_PIN 26
#endif
#ifndef LORA_RST_PIN
#define LORA_RST_PIN 27
#endif

// ---- Puente simulado a Ovenbird Cloud (SOLO simulacion, Wokwi) ----
// 1 = la unidad hace de "app": sube lo que publica por BLE a Ovenbird con HTTPS por WiFi y baja
// sus comandos (ver lib/cloud). El firmware REAL no lleva WiFi: la unidad nunca habla con la nube,
// lo hace la app Ovenbird Smart. Incompatible con UNIT_REAL_HW=1.
// El TOKEN no se escribe nunca aca (el proyecto de Wokwi es publico): se carga por el monitor
// serie con  cloud token <bridgeToken>  y vive solo en RAM.
#ifndef CLOUD_SIM
#define CLOUD_SIM 0
#endif
#if CLOUD_SIM && UNIT_REAL_HW
#error "CLOUD_SIM es solo para simulacion: no se combina con UNIT_REAL_HW=1"
#endif
#ifndef CLOUD_BASE_URL
#define CLOUD_BASE_URL "https://iotplatform.ovenbirdconsulting.com.ar"  // publica, no es un secreto
#endif
#ifndef CLOUD_WIFI_SSID
#define CLOUD_WIFI_SSID "Wokwi-GUEST"  // la red simulada de Wokwi (abierta)
#endif
#ifndef CLOUD_WIFI_PASS
#define CLOUD_WIFI_PASS ""
#endif
// Para VALIDAR el certificado del servidor, definir CLOUD_CA_CERT en config_local.h con el
// certificado raiz (PEM). Sin eso, en simulacion no se valida (ver README: limitaciones).

// ---- Interfaz local (OLED SSD1306 por I2C, LED de estado, buzzer) ----
// Pines por defecto del ESP32 (la placa Wemos D1 R32 usa los mismos I2C: SDA 21, SCL 22).
#ifndef OLED_SDA_PIN
#define OLED_SDA_PIN 21
#endif
#ifndef OLED_SCL_PIN
#define OLED_SCL_PIN 22
#endif
#ifndef OLED_I2C_ADDR
#define OLED_I2C_ADDR 0x3C
#endif
#define OLED_WIDTH 128
#define OLED_HEIGHT 64
#ifndef UI_LED_PIN
#define UI_LED_PIN 2  // LED integrado de la mayoria de las placas ESP32
#endif
#ifndef UI_BUZZER_PIN
#define UI_BUZZER_PIN 25
#endif
#ifndef UI_BUZZER_FREQ_HZ
#define UI_BUZZER_FREQ_HZ 2000
#endif
#ifndef UI_BUZZER_LEDC_CHANNEL
#define UI_BUZZER_LEDC_CHANNEL 0
#endif
// 0 = silencia el buzzer (la pantalla y el LED siguen funcionando).
#ifndef UI_BUZZER_ENABLED
#define UI_BUZZER_ENABLED 1
#endif

// ---- Supervision ----
// Si loop() no alimenta al watchdog de hardware en este tiempo, la placa se reinicia.
// Debe ser MUCHO mayor que la vuelta mas lenta posible (el Supervisor cuenta las lentas).
#ifndef WATCHDOG_TIMEOUT_S
#define WATCHDOG_TIMEOUT_S 10
#endif

// ---- Consola de desarrollo (monitor serie USB) ----
#ifndef CONSOLE_BAUD
#define CONSOLE_BAUD 115200
#endif

// 1 = los comandos tel/reboot/ack/rx pueden inyectar tramas "como si fueran del collar".
// Es SOLO para desarrollo: en una compilacion real (con BLE y radio de verdad) debe ser 0.
#ifndef ALLOW_COLLAR_SIM
#if UNIT_REAL_HW
#define ALLOW_COLLAR_SIM 0
#else
#define ALLOW_COLLAR_SIM 1
#endif
#endif
#if UNIT_REAL_HW && ALLOW_COLLAR_SIM
#error "ALLOW_COLLAR_SIM debe ser 0 con UNIT_REAL_HW=1: la consola no puede inyectar tramas del collar en la placa real"
#endif
