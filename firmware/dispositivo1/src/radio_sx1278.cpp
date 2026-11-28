#include "radio_sx1278.h"

#include "config.h"

#if COLLAR_RADIO == COLLAR_RADIO_LORA

#include <LoRa.h>
#include <SPI.h>

bool RadioSx1278::begin() {
  LoRa.setPins(LORA_NSS_PIN, LORA_RST_PIN, LORA_DIO0_PIN);
  ready_ = LoRa.begin(LORA_FREQUENCY_HZ) == 1;
  if (!ready_) return false;
  LoRa.setSignalBandwidth(LORA_BANDWIDTH_HZ);
  LoRa.setSpreadingFactor(LORA_SPREADING_FACTOR);
  LoRa.setCodingRate4(LORA_CODING_RATE_DENOMINATOR);
  LoRa.setSyncWord(LORA_SYNC_WORD);
  LoRa.setPreambleLength(LORA_PREAMBLE_SYMBOLS);
  LoRa.setTxPower(LORA_TX_POWER_DBM);
  LoRa.enableCrc();
  return true;
}

// Entrega el paquete recibido de a tramos: no pide otro hasta que se leyo el anterior.
size_t RadioSx1278::read(uint8_t* buf, size_t cap, ob::RxInfo* info) {
  if (!ready_) return 0;
  if (LoRa.available() <= 0 && LoRa.parsePacket() <= 0) return 0;
  size_t n = 0;
  while (n < cap && LoRa.available() > 0) buf[n++] = static_cast<uint8_t>(LoRa.read());
  if (info != nullptr) {
    info->rssi_dbm = static_cast<int8_t>(LoRa.packetRssi());
    info->snr_db = static_cast<int8_t>(LoRa.packetSnr());
  }
  return n;
}

// La transmision bloquea hasta terminar: como mucho unos 70 ms con la trama mas larga.
bool RadioSx1278::send(const uint8_t* frame, size_t len) {
  if (!ready_ || LoRa.beginPacket() != 1) return false;
  LoRa.write(frame, len);
  return LoRa.endPacket() == 1;
}

bool RadioSx1278::recover() {
  LoRa.end();
  return begin();
}

#endif
