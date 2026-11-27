/// NUNCA se compilo con el toolchain real ni se probo con el modulo (ver README). Escrito
// segun la API de RadioLib 6.x que fija platformio.ini; los nombres exactos hay que validarlos.
#include "config.h"
#include "radio_sx1278.h"

#if UNIT_REAL_HW
#include <Arduino.h>
#include <RadioLib.h>

namespace ob {
namespace {

constexpr uint8_t kRegVersion = 0x42;      // registro de version del SX127x
constexpr uint8_t kExpectedVersion = 0x12; // valor que informa el SX1278

class Sx1278Chip : public ILoRaChip {
 public:
  Sx1278Chip() : mod_(LORA_CS_PIN, LORA_DIO0_PIN, LORA_RST_PIN, RADIOLIB_NC), radio_(&mod_) {}

  bool configure() override {
    // Parametros OBLIGATORIOS para todos los grupos (especificacion §1).
    const int16_t st = radio_.begin(kLoraFreqHz / 1e6f, kLoraBandwidthHz / 1e3f, kLoraSpreadingFactor,
                                    kLoraCodingRateDenom, kLoraSyncWord, kLoraTxPowerDbm, kLoraPreambleSymbols);
    if (st != RADIOLIB_ERR_NONE) return false;
    return radio_.setCRC(true) == RADIOLIB_ERR_NONE;  // CRC de capa fisica ACTIVADO
  }

  bool selftest() override { return mod_.SPIreadRegister(kRegVersion) == kExpectedVersion; }

  bool start_receive() override { return radio_.startReceive() == RADIOLIB_ERR_NONE; }

  // DIO0 queda mapeado a RxDone al recibir y a TxDone al transmitir: se lee el pin, sin interrupciones.
  bool packet_ready() override { return digitalRead(LORA_DIO0_PIN) == HIGH; }

  size_t read_packet(uint8_t* buf, size_t cap, int8_t* rssi_dbm, int8_t* snr_db) override {
    uint8_t tmp[255];
    const size_t len = radio_.getPacketLength();
    *rssi_dbm = static_cast<int8_t>(radio_.getRSSI());
    *snr_db = static_cast<int8_t>(radio_.getSNR());
    if (len == 0 || len > sizeof(tmp)) {
      radio_.readData(tmp, 0);  // limpia la bandera
      return len > sizeof(tmp) ? len : 0;
    }
    if (radio_.readData(tmp, len) != RADIOLIB_ERR_NONE) return 0;  // CRC de capa fisica mal
    if (len > cap) return len;                                      // demasiado largo: el llamador lo descarta
    memcpy(buf, tmp, len);
    return len;
  }

  bool start_transmit(const uint8_t* buf, size_t len) override {
    // RadioLib 6.x pide un buffer NO const. startTransmit() copia los datos al FIFO del chip antes de
    // volver, asi que alcanza con una copia local (sin const_cast sobre memoria ajena).
    uint8_t tmp[64];
    if (len == 0 || len > sizeof(tmp)) return false;
    memcpy(tmp, buf, len);
    return radio_.startTransmit(tmp, len) == RADIOLIB_ERR_NONE;
  }
  bool transmit_done() override { return digitalRead(LORA_DIO0_PIN) == HIGH; }
  void finish_transmit() override { radio_.finishTransmit(); }

 private:
  Module mod_;
  SX1278 radio_;
};

}  // namespace

ILoRaChip* hw_lora_chip() {
  static Sx1278Chip chip;
  return &chip;
}

}  // namespace ob

#endif  // UNIT_REAL_HW
