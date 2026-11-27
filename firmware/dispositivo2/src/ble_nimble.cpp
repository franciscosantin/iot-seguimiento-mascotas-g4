// NUNCA se compilo con el toolchain real ni se probo con un celular (ver README). Escrito
// segun la API de NimBLE-Arduino 1.4.x; los nombres exactos hay que validarlos al compilar.
#include "ble_nimble.h"

#if UNIT_REAL_HW

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <esp_mac.h>

#include "ble_profile.h"

namespace ob {
namespace {

// La inbox la tocan la tarea BLE (onWrite/onDisconnect) y loop(): una seccion critica corta
// (copiar <= 32 bytes) alcanza y no bloquea nada importante.
portMUX_TYPE g_mux = portMUX_INITIALIZER_UNLOCKED;

BleNimBLE* g_self = nullptr;

class ServerCb : public NimBLEServerCallbacks {
 public:
  void onConnect(NimBLEServer* server, ble_gap_conn_desc* desc) override {
    bool reject = false;
    if (g_self != nullptr) g_self->on_connect_(desc->conn_handle, &reject);
    if (reject) server->disconnect(desc->conn_handle);
  }
  void onDisconnect(NimBLEServer*) override {
    if (g_self != nullptr) g_self->on_disconnect_();
    NimBLEDevice::startAdvertising();  // un solo central a la vez: al soltarse, se vuelve a publicitar
  }
};

class CommandCb : public NimBLECharacteristicCallbacks {
 public:
  void onWrite(NimBLECharacteristic* c) override {
    const std::string v = c->getValue();
    if (g_self != nullptr) g_self->on_write_(reinterpret_cast<const uint8_t*>(v.data()), v.size());
  }
};

ServerCb g_server_cb;
CommandCb g_command_cb;
int g_central_count = 0;  // centrales conectados (para rechazar el segundo)

}  // namespace

BleNimBLE::BleNimBLE() : connected_(false), location_(nullptr), status_(nullptr), ack_(nullptr) {}

bool BleNimBLE::begin() {
  g_self = this;

  // UID = MAC Bluetooth, en el orden en que se imprime (perfil v1).
  uint8_t uid[kBleUidLen];
  if (esp_read_mac(uid, ESP_MAC_BT) != ESP_OK) return false;
  char name[kBleNameMax];
  if (ble_device_name(uid, name, sizeof(name)) == 0) return false;

  NimBLEDevice::init(name);
  NimBLEServer* server = NimBLEDevice::createServer();
  server->setCallbacks(&g_server_cb);
  NimBLEService* svc = server->createService(kBleUuidService);
  if (svc == nullptr) return false;

  // Caracteristicas estaticas (solo lectura).
  NimBLECharacteristic* c = svc->createCharacteristic(kBleUuidProductId, NIMBLE_PROPERTY::READ);
  c->setValue(reinterpret_cast<const uint8_t*>(kBleProductId), strlen(kBleProductId));
  c = svc->createCharacteristic(kBleUuidDeviceUid, NIMBLE_PROPERTY::READ);
  c->setValue(uid, kBleUidLen);
  c = svc->createCharacteristic(kBleUuidProtoVersion, NIMBLE_PROPERTY::READ);
  const uint8_t proto = kBleProtoVersion;
  c->setValue(&proto, 1);
  c = svc->createCharacteristic(kBleUuidFwVersion, NIMBLE_PROPERTY::READ);
  char fw[kBleFwVersionMax];
  const size_t fwn = ble_format_fw_version(UNIT_FW_MAJOR, UNIT_FW_MINOR, UNIT_FW_PATCH, fw, sizeof(fw));
  c->setValue(reinterpret_cast<const uint8_t*>(fw), fwn);

  // Dinamicas.
  location_ = svc->createCharacteristic(kBleUuidLocation, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  status_ = svc->createCharacteristic(kBleUuidStatus, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  NimBLECharacteristic* cmd = svc->createCharacteristic(kBleUuidCommand, NIMBLE_PROPERTY::WRITE);
  cmd->setCallbacks(&g_command_cb);
  ack_ = svc->createCharacteristic(kBleUuidCommandAck, NIMBLE_PROPERTY::NOTIFY);
  svc->start();

  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->addServiceUUID(kBleUuidService);
  adv->setScanResponse(true);
  adv->setMinInterval(160);  // 100 ms (unidades de 0.625 ms)
  adv->setMaxInterval(800);  // 500 ms
  return NimBLEDevice::startAdvertising();
}

void BleNimBLE::on_connect_(uint16_t, bool* reject) {
  portENTER_CRITICAL(&g_mux);
  if (g_central_count >= 1) {
    *reject = true;  // ya hay una app conectada
  } else {
    ++g_central_count;
    connected_ = true;
  }
  portEXIT_CRITICAL(&g_mux);
}

void BleNimBLE::on_disconnect_() {
  portENTER_CRITICAL(&g_mux);
  // Si se cae el que estaba conectado (no el rechazado), se libera el lugar y se descarta lo pendiente.
  if (connected_) {
    connected_ = false;
    inbox_.clear();
    if (g_central_count > 0) --g_central_count;
  }
  portEXIT_CRITICAL(&g_mux);
}

void BleNimBLE::on_write_(const uint8_t* data, size_t len) {
  portENTER_CRITICAL(&g_mux);
  inbox_.push(data, len);
  portEXIT_CRITICAL(&g_mux);
}

size_t BleNimBLE::take_command_write(uint8_t* buf, size_t cap) {
  portENTER_CRITICAL(&g_mux);
  const size_t n = inbox_.pop(buf, cap);
  portEXIT_CRITICAL(&g_mux);
  return n;
}

void BleNimBLE::publish_location(const uint8_t data[kBleLocationLen]) {
  if (location_ == nullptr) return;
  location_->setValue(data, kBleLocationLen);
  if (connected_) location_->notify();
}

void BleNimBLE::publish_status(const uint8_t data[kBleStatusLen]) {
  if (status_ == nullptr) return;
  status_->setValue(data, kBleStatusLen);
  if (connected_) status_->notify();
}

void BleNimBLE::notify_command_ack(const uint8_t data[kBleAckLen]) {
  if (ack_ == nullptr || !connected_) return;  // sin nadie conectado no hay a quien avisar
  ack_->setValue(data, kBleAckLen);
  ack_->notify();
}

}  // namespace ob

#endif  // UNIT_REAL_HW
