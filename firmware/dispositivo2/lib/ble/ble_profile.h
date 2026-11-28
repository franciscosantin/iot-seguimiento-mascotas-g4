// Perfil GATT BLE v1 de la unidad: UUIDs, nombre de publicidad y version de firmware.
// Es logica PURA (strings y numeros): lo que la pila NimBLE real necesita, pero probado en la PC.
//
// UUIDs en texto canonico (la forma que aceptan NimBLE y las apps). Base comun
// 6f76656e-6269-7264-xxxx-000000000000 ("ovenbird" en ASCII).
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ob {

constexpr const char* kBleUuidService = "6f76656e-6269-7264-0001-000000000000";
constexpr const char* kBleUuidProductId = "6f76656e-6269-7264-0002-000000000000";
constexpr const char* kBleUuidDeviceUid = "6f76656e-6269-7264-0003-000000000000";
constexpr const char* kBleUuidProtoVersion = "6f76656e-6269-7264-0004-000000000000";
constexpr const char* kBleUuidFwVersion = "6f76656e-6269-7264-0005-000000000000";
constexpr const char* kBleUuidLocation = "6f76656e-6269-7264-0010-000000000000";
constexpr const char* kBleUuidStatus = "6f76656e-6269-7264-0011-000000000000";
constexpr const char* kBleUuidCommand = "6f76656e-6269-7264-0020-000000000000";
constexpr const char* kBleUuidCommandAck = "6f76656e-6269-7264-0021-000000000000";

constexpr const char* kBleProductId = "ob.lora.unit";
constexpr uint8_t kBleProtoVersion = 1;
constexpr size_t kBleUidLen = 6;
constexpr size_t kBleNameMax = 8;       // "OB-" + 4 hex + NUL
constexpr size_t kBleFwVersionMax = 16;  // la caracteristica admite hasta 16 bytes

// Firmware de ESTA unidad (no el del collar). Se muestra en la app via FW_VERSION.
#ifndef UNIT_FW_MAJOR
#define UNIT_FW_MAJOR 1
#endif
#ifndef UNIT_FW_MINOR
#define UNIT_FW_MINOR 0
#endif
#ifndef UNIT_FW_PATCH
#define UNIT_FW_PATCH 0
#endif

// "OB-" + ultimos 4 hex (MAYUSCULA) del UID. Escribe NUL al final; devuelve el largo (7), o 0
// si `cap` no alcanza (cap >= kBleNameMax).
size_t ble_device_name(const uint8_t uid[kBleUidLen], char* out, size_t cap);

// "major.minor.patch" en UTF-8 sin NUL; devuelve cuantos bytes escribio (<= kBleFwVersionMax), 0 si no entra.
size_t ble_format_fw_version(uint8_t major, uint8_t minor, uint8_t patch, char* out, size_t cap);

}  // namespace ob
