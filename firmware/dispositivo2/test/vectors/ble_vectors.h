// Vectores de prueba OFICIALES del Perfil BLE v1 (ble-test-vectors.json de la
// catedra). Little-endian. Los campos esperados estan en los comentarios.
#pragma once

#include <stdint.h>

// location-valid: lat -38.0055, lon -57.5426, hdop 1.2, fix 3, ts 1731180000
static const uint8_t kBleVecLocationValid[16] = {0x28, 0xd2, 0x58, 0xe9, 0x30, 0xb2, 0xb3, 0xdd,
                                                 0x78, 0x00, 0x03, 0x00, 0xe0, 0xb5, 0x2f, 0x67};

// location-no-fix: todo en 0, hdop desconocido (0xFFFF), fix 0
static const uint8_t kBleVecLocationNoFix[16] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                                 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

// status-normal: bat 87, rssi -92, snr 7, online, seq 41, age 3
static const uint8_t kBleVecStatusNormal[8] = {0x57, 0xa4, 0x07, 0x01, 0x29, 0x00, 0x03, 0x00};

// status-extreme: bat desconocida (255), rssi -120, snr -5, offline, seq 65535, age 65535
static const uint8_t kBleVecStatusExtreme[8] = {0xff, 0x88, 0xfb, 0x00, 0xff, 0xff, 0xff, 0xff};

// command-find-me: cmd_id 7, opcode 1 (find_me), arg 10 s
static const uint8_t kBleVecCommandFindMe[5] = {0x07, 0x00, 0x01, 0x0a, 0x00};

// command-ack-ok: cmd_id 7, result 0
static const uint8_t kBleVecAckOk[3] = {0x07, 0x00, 0x00};
