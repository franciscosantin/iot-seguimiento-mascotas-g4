# Firmware de la Unidad (ESP32) — Grupo 4, *Buscar y guiar*

Puente LoRa <-> BLE entre el collar y la app Ovenbird Smart.
Estado: **en construccion**. Este README crece junto con el codigo.

## Estado de implementacion

| Modulo | Estado | Donde |
| --- | --- | --- |
| CRC-16/CCITT-FALSE | hecho, con tests | `lib/crc16` |
| Codec de tramas LoRa (decode/encode + validacion en 7 pasos) | hecho, con tests | `lib/frame_codec` |
| Parser de flujo con re-sincronizacion (para RadioSim) | hecho, con tests | `lib/frame_codec/frame_stream.*` |
| `ble_codec` (LOCATION/STATUS/COMMAND/ACK en little-endian, validacion de COMMAND, conversiones LoRa->BLE) | hecho, con tests | `lib/ble_codec` |
| Helpers de bytes (big y little-endian) | hecho | `lib/bytes` |
| `CollarLink` (duplicados, reinicio, online/offline, antiguedad, trazabilidad) | hecho, con tests | `lib/collar_link` |
| `CommandBridge` (ACK real, cola, timeouts) | pendiente | |
| `IRadio` / `RadioSim` / `RadioLoRa`, `IBle` / `BleSim` / `BleNimBLE` | pendiente | |
| UI (OLED/LED/buzzer), `main.cpp`, `config.h`, watchdog | pendiente | |

## Como correr las pruebas

Requisitos: `g++` (C++11) y `make`. No hace falta placa ni simulador.

    make test

Compila `lib/` (logica pura, sin Arduino) con AddressSanitizer y UBSan y corre:

- el CRC (incluye el vector `"123456789" -> 0x29B1`);
- los **6 vectores oficiales del perfil BLE** (leer y volver a escribir los bytes);
- los **8 vectores oficiales** de la especificacion LoRa: decodifican con los campos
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
| `ble_codec` solo arma/lee bytes: no usa Bluetooth. La parte que habla BLE de verdad sera una capa fina aparte | Independencia (BLE no se puede simular en Wokwi) |
| COMMAND (de la app) exige largo exacto de 5 bytes y rangos antes de actuar | Entradas no confiables |
| Posicion sin fix: lat/lon/ts en 0; datos absurdos (FIX=3, coordenadas fuera de rango) se rechazan | Integridad |
| Conversiones con aritmetica de 64 bits y saturacion (nunca "dan la vuelta") | Estabilidad |
| `CollarLink` no lee el reloj: recibe `now_ms` y resta uint32 sin signo (sigue bien cuando `millis()` da la vuelta) | Estabilidad, Verificabilidad |
| Duplicados: se comparan contra los ultimos 4 SEQ; un REINICIO borra el historial y el intervalo conocido | Integridad, Trazabilidad |
| Toda trama valida (aun duplicada o con datos absurdos) prueba que el enlace vive; solo las aceptadas actualizan el dato | Tolerancia a fallas de enlace |
| Contadores de aceptadas, duplicadas, invalidas, perdidas y desordenadas | Trazabilidad, Diagnostico |
| La regla "datos absurdos" vive en un solo lugar (`telemetry_is_plausible`) y la usan `CollarLink` y `ble_codec` | Modularidad (sin duplicacion) |

## Limitaciones conocidas

- El codec valida la **estructura** de la trama, no la **semantica** de los datos
  (por ejemplo, lat/lon fuera de rango o `FIX = 3`). Eso corresponde a `CollarLink`.
- El parser de flujo no tiene timeout entre bytes: un encabezado falso con `LEN`
  grande retiene una trama real hasta completar `LEN` bytes. Con `RadioLoRa` no
  aplica (entrega paquetes completos); con `RadioSim` se resuelve al llegar mas bytes.
- Anti-repeticion limitada: solo se recuerdan los ultimos 4 SEQ. Una trama capturada
  y repetida mas tarde con un SEQ viejo se acepta (y se cuenta como `out_of_order`).
  Rechazar los SEQ "hacia atras" podria dejar la unidad trabada si el collar se
  reinicia y se pierden sus 3 tramas con REINICIO, asi que no se hizo. Una solucion
  real requiere firmar las tramas, que cambia el protocolo comun.
- Con REINICIO=1 se borra el historial en cada una de las 3 tramas, asi que una de
  ellas repetida se acepta dos veces (inofensivo: el mismo dato).
- `CollarLink` supone que se llama a `poll()` en cada vuelta del loop.
- `ble_codec` valida el FORMATO de los bytes BLE, no el comportamiento de un
  celular real conectado. BLE y el hardware real no se pueden validar sin placa.
- El campo `ts` de LOCATION lo aporta quien llama; la unidad no tiene reloj con
  fecha, asi que lo normal sera 0 (desconocido). A confirmar con la catedra.
