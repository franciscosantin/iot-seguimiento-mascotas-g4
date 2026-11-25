# Firmware de la Unidad (ESP32) — Grupo 4, *Buscar y guiar*

Puente LoRa <-> BLE entre el collar y la app Ovenbird Smart.
Estado: **en construccion**. Este README crece junto con el codigo.

## Estado de implementacion

| Modulo | Estado | Donde |
| --- | --- | --- |
| CRC-16/CCITT-FALSE | hecho, con tests | `lib/crc16` |
| Codec de tramas LoRa (decode/encode + validacion en 7 pasos) | hecho, con tests | `lib/frame_codec` |
| Parser de flujo con re-sincronizacion (para RadioSim) | hecho, con tests | `lib/frame_codec/frame_stream.*` |
| `ble_codec` (LOCATION/STATUS/COMMAND/ACK, little-endian) | pendiente | |
| `CollarLink` (dedup, online/offline, edad del fix) | pendiente | |
| `CommandBridge` (ACK real, cola, timeouts) | pendiente | |
| `IRadio` / `RadioSim` / `RadioLoRa`, `IBle` / `BleSim` / `BleNimBLE` | pendiente | |
| UI (OLED/LED/buzzer), `main.cpp`, `config.h`, watchdog | pendiente | |

## Como correr las pruebas

Requisitos: `g++` (C++11) y `make`. No hace falta placa ni simulador.

    make test

Compila `lib/` (logica pura, sin Arduino) con AddressSanitizer y UBSan y corre:

- el CRC (incluye el vector `"123456789" -> 0x29B1`);
- los **8 vectores oficiales** de la especificacion: decodifican con los campos
  esperados y, al re-codificarlos, producen exactamente los mismos bytes;
- un caso negativo por cada paso de validacion, TLV desconocidos y fuzzing
  (bytes al azar, tramas truncadas, falsos SYNC).

Los tests usan la API de Unity. `test/shim/unity.h` es un reemplazo minimo solo
para correr con `g++`; con PlatformIO se usara el Unity real (`pio test -e native`,
pendiente de configurar y de validar).

## Decisiones tomadas hasta ahora y su justificacion

| Decision | Requisito no funcional |
| --- | --- |
| La logica pura vive en `lib/` y no incluye `Arduino.h` | Independencia, Verificabilidad |
| Validacion en el orden estricto de la especificacion; se descarta al primer fallo y se informa el motivo (`DecodeStatus`) | Integridad, Diagnostico |
| Ninguna lectura fuera de `LEN`; cada TLV se verifica contra el fin de la trama | Entradas no confiables |
| TLV desconocidos (o conocidos con largo inesperado) se saltan sin descartar la trama | Interoperabilidad, extensibilidad |
| Buffers de tamano fijo (64 bytes), sin `malloc` ni `String` | Estabilidad |
| El parser de flujo descarta **solo el primer byte** ante CRC invalido | Integridad (un falso SYNC no esconde una trama valida) |
| Tests contra los bytes oficiales, casos negativos y fuzzing con sanitizers | Verificabilidad |

## Limitaciones conocidas

- El codec valida la **estructura** de la trama, no la **semantica** de los datos
  (por ejemplo, lat/lon fuera de rango o `FIX = 3`). Eso corresponde a `CollarLink`.
- El parser de flujo no tiene timeout entre bytes: un encabezado falso con `LEN`
  grande retiene una trama real hasta completar `LEN` bytes. Con `RadioLoRa` no
  aplica (entrega paquetes completos); con `RadioSim` se resuelve al llegar mas bytes.
- BLE y el hardware real no se pueden validar sin placa.
