// ILoRaChip: lo MINIMO que RadioLoRa necesita del modulo SX1278.
//
// Existe para separar la logica de la radio real (half-duplex, cola de paquetes,
// tiempo de espera de la transmision, recuperacion) del acceso al chip: la logica
// se prueba en la PC con un chip falso, y la unica parte sin probar es la capa fina
// que habla con la libreria del chip (src/radio_sx1278.cpp).
//
// Todas las operaciones son NO bloqueantes.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ob {

// Parametros fisicos OBLIGATORIOS para todos los grupos (especificacion §1).
constexpr uint32_t kLoraFreqHz = 433175000;  // 433.175 MHz
constexpr uint32_t kLoraBandwidthHz = 125000;
constexpr uint8_t kLoraSpreadingFactor = 7;
constexpr uint8_t kLoraCodingRateDenom = 5;  // 4/5
constexpr uint8_t kLoraSyncWord = 0x12;
constexpr int8_t kLoraTxPowerDbm = 14;
constexpr uint16_t kLoraPreambleSymbols = 8;
// El CRC de capa fisica va ACTIVADO siempre.

class ILoRaChip {
 public:
  virtual ~ILoRaChip() {}

  // Reinicia el modulo y lo deja configurado con los parametros de arriba (CRC activado).
  // false si no contesta o rechaza la configuracion.
  virtual bool configure() = 0;
  // Autodiagnostico barato: el modulo contesta lo esperado (registro de version). No altera el estado.
  virtual bool selftest() = 0;

  virtual bool start_receive() = 0;
  // Hay un paquete completo esperando (llego y paso el CRC de capa fisica, o fallo el CRC).
  virtual bool packet_ready() = 0;
  // Lee el paquete y completa rssi/snr. Devuelve su largo, o 0 si el paquete era invalido
  // (CRC de capa fisica mal). Si el largo supera `cap` no se copia nada y se devuelve el largo real.
  virtual size_t read_packet(uint8_t* buf, size_t cap, int8_t* rssi_dbm, int8_t* snr_db) = 0;

  virtual bool start_transmit(const uint8_t* buf, size_t len) = 0;
  virtual bool transmit_done() = 0;
  virtual void finish_transmit() = 0;
};

}  // namespace ob
