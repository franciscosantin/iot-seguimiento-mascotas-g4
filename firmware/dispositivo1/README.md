# Firmware del Collar (Arduino Nano) — Grupo 4, *Buscar y guiar*

El collar obtiene su posición, la transmite periódicamente a la unidad por LoRa y atiende sus
comandos: hacer sonar el aviso, cambiar el intervalo de reporte y enviar una telemetría a pedido.

Solo habla con la unidad. No tiene Bluetooth ni WiFi, no se conecta al celular ni a la nube y no
lleva credenciales. Su único contrato es la Interfaz 1 de
[`docs/ESPECIFICACION_INTEROPERABILIDAD_COMPLETA.md`](../../docs/ESPECIFICACION_INTEROPERABILIDAD_COMPLETA.md),
con lo que agrega [`docs/EXTENSION_GRUPO_4.md`](../../docs/EXTENSION_GRUPO_4.md).

> **Alcance de lo que hay hoy.** La lógica está completa y probada en la PC (102 pruebas), incluida
> una prueba cruzada contra la unidad real del grupo (`firmware/dispositivo2`). Los tres entornos
> compilan para el Nano con PlatformIO, y el entorno de consola se ejecutó en Wokwi con un recorrido
> manual (telemetría, comandos, aviso y pérdida de señal del GPS). **No se probó en placa**: el
> driver de la radio SX1278 y la lectura del GPS real están compilados pero nunca corrieron con
> hardware. Tampoco se conectó el collar con la unidad dentro de Wokwi.

## Arquitectura

```text
                                  lib/  (lógica pura, sin Arduino, se prueba en la PC)
                     ┌────────────────────────────────────────────────────────────┐
 GPS ──NMEA──> TinyGPS++ ──lectura──>            Collar::tick(ahora, gps, batería)  │
 (ruta o NEO-6M)     │                 ┌──────────────┬──────────────┬────────────┐ │
 batería ──ADC──────>│                 │ FrameStream  │ CommandHandler│  FindMe   │ │
                     │   radio ─bytes─>│ decode_frame │ valida, ACK, │ temporiza  │─┼─> buzzer + LED
                     │   radio <─trama─│ encode_*     │ idempotencia │ y patrón   │ │
                     │                 └──────────────┴──────────────┴────────────┘ │
                     └────────────────────────────────────────────────────────────┘
                                  src/  (pegamento Arduino: pines, puertos, librerías)
```

- **`lib/`** decide todo y no incluye `Arduino.h`. Recibe el tiempo y los datos como parámetros, por
  eso se prueba entera con `g++`.
- **`src/`** solo mueve datos: lee el GPS y la batería, llama a `Collar::tick()` una vez por vuelta
  del `loop()` y aplica al buzzer y al LED lo que la lógica indica.
- La radio es la única dependencia detrás de una interfaz (`IRadio`), con tres implementaciones.

Flujo de una vuelta del `loop()`: alimentar el watchdog, leer el GPS, leer la consola (si está),
`Collar::tick()` (recibir comandos, mandar el ACK pendiente, mandar telemetría si toca), aplicar el
aviso.

## Estado de implementación

| Módulo | Estado | Dónde |
| --- | --- | --- |
| CRC, codec de tramas, parser de flujo, `IRadio` | Copiados de la unidad, con sus pruebas contra los vectores oficiales | `lib/crc16`, `lib/frame_codec`, `lib/bytes`, `lib/radio` |
| `FindMe`: aviso con vencimiento local, tope de 60 s y patrón intermitente | Hecho, con pruebas | `lib/find_me` |
| `CommandHandler`: catálogo común, rangos, ACK, idempotencia | Hecho, con pruebas | `lib/command_handler` |
| `Collar`: telemetría periódica, tramas de reinicio, estados del GPS, recuperación de la radio | Hecho, con pruebas | `lib/collar` |
| Generador NMEA desde una ruta pregrabada | Hecho, con pruebas | `lib/nmea_route` |
| Conversión de la batería | Hecho, con pruebas | `lib/battery` |
| Consola de desarrollo (líneas y comandos) | Hecho, con pruebas | `lib/collar_console` |
| Pegamento Arduino, consola por monitor serie, GPS por TinyGPS++ | Hecho; ejecutado en la PC con un `Arduino.h` de mentira y en Wokwi | `src/`, `tools/arduino_stub` |
| RadioSim por puerto serie (tramas crudas) | Compila; sin probar contra otra simulación | `src/radio_serial.*` |
| Radio SX1278 y GPS NEO-6M | Compila; **sin probar en placa** | `src/radio_sx1278.*`, `src/gps.cpp` |
| Proyecto Wokwi (Nano, buzzer, LED, llave "GPS sin señal") | Hecho; ejecutado en Wokwi | `diagram.json`, `wokwi.toml` |

## Cómo correr las pruebas

Requisito: `g++` con C++11. No hace falta placa ni simulador.

    powershell -ExecutionPolicy Bypass -File .\test.ps1

En Linux, macOS o WSL: `make test` (agrega AddressSanitizer y UBSan; el `Makefile` está escrito pero
no se ejecutó en la PC donde se desarrolló, que no tiene `make`).

| Suite | Pruebas | Qué cubre |
| --- | --- | --- |
| `test_protocol` | 13 | CRC, los 8 vectores oficiales (leer y volver a escribir los mismos bytes), un caso por cada paso de validación, parser de flujo con basura y falsos `AA 55` |
| `test_find_me` | 8 | Arranque, apagado solo, `0` lo corta, un comando nuevo reemplaza el tiempo, tope de 60 s, vuelta de `millis()` |
| `test_command_handler` | 14 | Cada comando, rangos, `PLEN` incorrecto, código desconocido, retransmisión que no se re-ejecuta |
| `test_collar` | 24 | Primera trama igual al vector oficial de reinicio, 3 tramas con `REINICIO`, período y desfase, GPS sin señal, batería desconocida, ACK oficial de `FIND_ME`, fallas y recuperación de la radio, y una prueba de caos |
| `test_nmea_route` | 9 | Formato y suma de control NMEA, ida y vuelta de coordenadas, recorrido de la ruta, batería |
| `test_console` | 9 | Líneas con tope fijo, comandos, entradas mal escritas y al azar |
| `test_e2e_unit` | 15 | **Prueba cruzada con la unidad del grupo** (ver abajo) |
| `check_main` | 10 | `setup()` y `loop()` de `src/main.cpp` con un `Arduino.h` de mentira y el TinyGPS++ real |

**Prueba cruzada (`test_e2e_unit`).** Une el `Collar` de esta carpeta con la `Unit` real de
`firmware/dispositivo2` por dos radios simuladas, con una app BLE simulada. Verifica que la unidad ve
al collar online con su posición y su versión, que `find_me` escrito por la app termina en
`COMMAND_ACK ok` y suena 10 s, que con tramas perdidas hay reintento y **una sola** ejecución, que un
collar inalcanzable se informa como "sin respuesta", que `set_interval` cambia el período del collar y
el `T_offline` de la unidad, los reinicios de cada lado, y diez minutos con 30 % de pérdida al azar.
En ese binario el protocolo es la copia de la unidad (así no hay símbolos repetidos); la copia del
collar se verifica aparte contra los vectores oficiales. Si la carpeta `dispositivo2` no está, la
suite se omite.

**`check_main`** necesita el TinyGPS++ que descarga PlatformIO; si todavía no se compiló, se omite.
Comprueba, entre otras cosas, que la primera trama que sale por el puerto serie es byte a byte el
vector oficial de telemetría con reinicio, pasando por el generador NMEA y el TinyGPS++ real. Para
eso se compila con la medición de batería habilitada (`BATTERY_ENABLED=1`) y la lectura al 100 %,
que es lo que lleva el vector; así también queda ejercitado ese camino.

Además se verificó que las pruebas detectan errores: se rompió la lógica a propósito en seis puntos
(sin idempotencia, sin `FW_VERSION` a pedido, fix aunque la posición sea vieja, sin bandera
`REINICIO`, aviso sin vencimiento, intervalo que no cambia el período) y en los seis casos alguna
suite falló.

## Cómo compilar

Requisito: PlatformIO (`pip install platformio` o la extensión de VS Code).

    python -m platformio run                  compila nano_sim
    python -m platformio run -e nano_link
    python -m platformio run -e nano_real

| Entorno | Radio | Puerto serie del Nano | GPS | Para qué |
| --- | --- | --- | --- | --- |
| `nano_sim` (por defecto) | Consola | Texto: muestra las tramas en hexadecimal y acepta comandos | Ruta simulada | Proyecto Wokwi y desarrollo |
| `nano_link` | `RadioSim` de la especificación | Tramas crudas, 115200 8N1, sin texto | Ruta simulada | Conectar con una unidad simulada, propia o de otro grupo |
| `nano_real` | SX1278 | Registros de diagnóstico | NEO-6M | Placa |

El Nano tiene un solo puerto serie. No puede llevar a la vez texto y tramas crudas sin ensuciar el
enlace, por eso son entornos separados.

Uso de memoria medido (ATmega328P: 2048 bytes de RAM, 30 720 de flash):

| Entorno | RAM estática | Flash |
| --- | --- | --- |
| `nano_sim` | 1163 B (56,8 %) | 17 098 B (55,7 %) |
| `nano_link` | 889 B (43,4 %) | 13 148 B (42,8 %) |
| `nano_real` | 886 B (43,3 %) | 16 732 B (54,5 %) |

## Cómo probarlo en Wokwi

El collar se ejecutó en Wokwi el 2026-11-28 y el recorrido de esta sección funcionó (ver "Qué se
validó y cómo").

**En VS Code** (usa el `.hex` que compila PlatformIO; no hay que cargar archivos a mano):

1. Abrir como carpeta de trabajo `firmware/dispositivo1` (`Archivo -> Abrir carpeta`). La extensión
   de Wokwi busca `wokwi.toml` y `diagram.json` en la raíz de la carpeta abierta.
2. En la terminal: `python -m platformio run`. Genera `.pio/build/nano_sim/firmware.hex`, que es el
   archivo al que apunta `wokwi.toml`.
3. La primera vez: `F1 -> Wokwi: Request a New License` (gratuita, pide una cuenta de Wokwi).
4. `F1 -> Wokwi: Start Simulator`. Se abre el circuito con el monitor serie debajo.
5. Después de cambiar código: repetir el paso 2 y reiniciar la simulación.

**En wokwi.com** (es lo que da el enlace público que pide la entrega):

1. `python tools/make_wokwi_package.py` arma `wokwi_package/` con todo en una sola carpeta.
2. En wokwi.com crear un proyecto nuevo de **Arduino Nano**.
3. Reemplazar el contenido de `sketch.ino` y de `diagram.json` por los de `wokwi_package/`.
4. Subir el resto de los `.h` y `.cpp` con el menú de la flecha que está junto a las pestañas del
   editor (crear o subir archivos).
5. En la pestaña `Library Manager`, botón `+`, agregar **TinyGPSPlus** (o subir `libraries.txt`).
6. Botón de iniciar. Wokwi compila ahí mismo; no se carga el `.hex`.
7. Guardar el proyecto (pide iniciar sesión) y copiar el enlace al README de la raíz.

El circuito tiene el buzzer (D5), un LED (D6) y una llave "GPS sin señal" (D7). En el monitor
serie:

```text
Collar Grupo 4 listo. DEV_ID 0x0401 fw 1.0.0
Escribi help.
TX AA 55 01 01 1C 04 01 00 00 16 FD EF FD 36 FC 85 2A E8 FF 00 00 01 03 01 00 00 24 F4
   telemetria seq=0 gps=3D edad=0s bat=? reinicio fw=1.0.0
> find 10
RX AA 55 01 02 0D 04 01 01 02 01 0A B0 A2
   comando id=1 codigo=2 params=0A
TX AA 55 01 03 0C 04 01 01 02 00 0B 6C
   ack id=1 codigo=2 resultado=OK
```

La consola hace el papel de la unidad:

| Comando | Qué hace |
| --- | --- |
| `find <s>` | Arma un `FIND_ME`. El buzzer y el LED parpadean `<s>` segundos; `find 0` lo corta; `find 61` devuelve `PARAMETRO_INVALIDO` |
| `interval <s>` | Arma un `SET_INTERVAL` (válido de 5 a 3600) |
| `req` | Arma un `REQUEST_TELEMETRY`: sale el ACK y una telemetría con `fw=` |
| `rx <hex>` | Inyecta bytes crudos |
| `status` | Estado y contadores |

Tramas para pegar con `rx`:

| Caso | Línea |
| --- | --- |
| Vector oficial `FIND_ME 10` (responde el ACK oficial `... 02 02 00 52 3C`) | `rx AA 55 01 02 0D 04 01 02 02 01 0A 2B 7E` |
| El mismo vector otra vez antes de 10 s: ACK repetido, el aviso no vuelve a empezar | (la misma línea) |
| Comando de otro grupo (`0x70`): `NO_SOPORTADO` | `rx AA 55 01 02 0C 04 01 09 70 00 74 97` |
| Comando para el collar de otro grupo (`DEV_ID 0x0701`): se ignora, sin ACK | `rx AA 55 01 02 0D 07 01 09 02 01 0A FB 81` |
| CRC inválido: se descarta | `rx AA 55 01 02 0D 04 01 02 02 01 0A 00 00` |

Para ver el envejecimiento de la posición: mover la llave "GPS sin señal". A los 5 s las tramas pasan
a `gps=NO`, con `LAT` y `LON` en cero y `edad` creciendo. La batería figura como desconocida
(`bat=?`, byte `FF` en la trama) porque en la simulación no se mide.

Los proyectos gratuitos de Wokwi son públicos. El collar no tiene claves ni identificadores reales:
el `DEV_ID` de prueba y la ruta (un lugar público) son valores de simulación. No copiar ahí
`include/config_local.h`.

**Conectar el collar con la unidad en simulación.** La forma verificada es la prueba cruzada en la PC.
Para hacerlo en Wokwi se compila `nano_link` y se cruzan el TX y el RX del Nano con `RX2`/`TX2` del
ESP32. La documentación de Wokwi no dice si puede ejecutar dos microcontroladores en un mismo
diagrama, y no se probó.

## Configuración

Todo está en [`include/config.h`](include/config.h). Para cambiar un valor sin tocar ese archivo se lo
redefine en `include/config_local.h`, que está en `.gitignore`.

| Valor | Por defecto | Qué es |
| --- | --- | --- |
| `COLLAR_GROUP_NUMBER`, `COLLAR_NUMBER` | 4, 1 | Forman el `DEV_ID` (`0x0401`). La unidad debe tener el mismo |
| `COLLAR_FW_MAJOR/MINOR/PATCH` | 1.0.0 | Versión que viaja en el TLV `FW_VERSION` |
| `COLLAR_RADIO` | 0 | 0 consola, 1 `RadioSim`, 2 SX1278. Lo fija cada entorno |
| `TELEMETRY_INTERVAL_S` | 10 | Intervalo de reporte al encender |
| `TELEMETRY_JITTER_PCT` | 10 | Desfase aleatorio del período, en ± %. 0 lo desactiva |
| `ACK_DELAY_MS` | 50 con SX1278, 0 en simulación | Espera antes de transmitir un ACK |
| `GPS_SIMULATED` | 1 salvo en `nano_real` | Ruta pregrabada o módulo real |
| `GPS_SIM_SECONDS_PER_LEG` | 30 | Segundos entre dos puntos de la ruta |
| `BATTERY_ENABLED` | 0 | 0 informa batería desconocida (`0xFF`); 1 lee `BATTERY_PIN` (placa con divisor resistivo) |
| `BATTERY_ADC_EMPTY`, `BATTERY_ADC_FULL` | 0, 1023 | Lecturas de batería vacía y llena |
| `WATCHDOG_ENABLED` | 1 | Watchdog de hardware de 8 s |
| Pines | D5 buzzer, D6 LED, D7 llave GPS; en placa A0 batería, D4/D3 GPS, D10/D9/D2 radio | Deben coincidir con el cableado |

## Decisiones de diseño y su justificación

| Decisión | Requisito no funcional |
| --- | --- |
| La lógica vive en `lib/` y no incluye `Arduino.h`; `Collar::tick()` recibe el tiempo, la lectura del GPS y la batería | Independencia, Verificabilidad |
| El protocolo (CRC, codec, parser de flujo) es una **copia** del de la unidad, en esta carpeta. El collar compila solo y no depende de la carpeta de otro. Costo: un cambio en el protocolo hay que hacerlo en los dos lugares; los vectores oficiales están en las pruebas de ambos y detectan una diferencia | Modularidad, Interoperabilidad |
| Una sola interfaz virtual, `IRadio`, porque es la única pieza con varias implementaciones (consola, puerto serie, SX1278). GPS, batería y aviso entran y salen como datos simples | Independencia, Estabilidad (menos RAM en un micro de 2 KB) |
| Validación en los 7 pasos de la especificación antes de ejecutar nada; un comando con CRC malo, de otro `DEV_ID` o mal formado se descarta sin respuesta | Integridad, Entradas no confiables |
| Rangos de parámetros verificados (`SET_INTERVAL` 5 a 3600, `FIND_ME` 0 a 60, `PLEN` exacto). Fuera de rango: `INVALID_PARAM`. Código desconocido o de otro grupo: `UNSUPPORTED` | Entradas no confiables, Interoperabilidad |
| Al enviar se aplica la misma regla estricta que usa la unidad al recibir: el codificador se niega a armar una telemetría que sería descartada | Integridad, Interoperabilidad |
| Sin fix: `FIX` = 0 y `LAT` = `LON` = 0, y `FIX_AGE` sigue contando. Hay fix si la última posición válida tiene menos de 5 s (el GPS entrega una por segundo) | Interoperabilidad (la unidad descarta lo contrario), Tolerancia a fallas de enlace (la demora queda visible) |
| `SEQ` propio por trama, que solo avanza si la radio aceptó la transmisión; bandera `REINICIO` y `FW_VERSION` en las 3 primeras tramas | Trazabilidad |
| Telemetría sin reintentos ni confirmación: una trama perdida se reemplaza por la siguiente | Tolerancia a fallas de enlace, Eficiencia del canal |
| Intervalo por defecto de 10 s, y **no se guarda entre reinicios**. La unidad, al ver `REINICIO`, olvida el intervalo y vuelve a tolerar 60 s de silencio; si el collar recordara 300 s, la unidad lo mostraría caído. Con 10 s entran 6 tramas en esos 60 s | Recuperación, Interoperabilidad |
| Desfase aleatorio de ±10 % en cada período. Los 8 grupos comparten frecuencia: dos collares con el mismo período exacto que chocan una vez, chocan siempre. El promedio no cambia. `T_offline` tiene 30 s de margen | Eficiencia del canal |
| Idempotencia: es una retransmisión la trama con el mismo `CMD_ID`, código y parámetros recibida dentro de los 10 s. Se reenvía el mismo ACK sin ejecutar. Pasados 10 s se ejecuta: una unidad que se reinició y repite un `CMD_ID` viejo igual hace sonar el collar | Integridad, Recuperación, requisito de la variante |
| El ACK sale siempre antes que la telemetría pedida, y en placa espera 50 ms: la unidad es half-duplex y necesita volver a escuchar | Tolerancia a fallas de enlace |
| El aviso se apaga solo al vencer, tiene un tope duro de 60 s aunque el valor llegue mal, arranca apagado y un reinicio lo deja apagado | Estado seguro |
| Aviso intermitente (200 ms cada 400 ms), LED y buzzer juntos: se ubica mejor que un tono continuo y gasta la mitad | Eficiencia, requisito de la variante |
| Watchdog de hardware de 8 s alimentado en cada vuelta. Tras el reinicio, las tramas con `REINICIO` le avisan a la unidad | Recuperación |
| Si la radio rechaza 3 transmisiones seguidas, o no inició al encender, se la reinicializa cada 5 s sin detener el resto | Recuperación |
| Los tiempos de recuperación son fijos, sin espera creciente (ver "Watchdog y reintentos") | Eficiencia del canal, Estado seguro |
| Sin memoria dinámica ni `String`; buffers fijos; como mucho 8 lecturas de radio por vuelta; restas de tiempo sin signo, que siguen bien cuando `millis()` da la vuelta | Estabilidad |
| GPS simulado dentro del firmware: un generador escribe sentencias `GGA` y `GSA` desde una ruta y se las pasa a TinyGPS++ carácter por carácter, igual que el módulo real. No se genera `RMC` porque no aporta nada que el collar use | Independencia, lo que pide la consigna |
| Coordenadas con enteros de punta a punta (`rawLat()` de TinyGPS++), sin punto flotante | Estabilidad, Eficiencia (flash) |
| La batería se informa como desconocida (`0xFF`), que la especificación permite: en la simulación no hay nada que medir y no se inventa un valor. Para una placa queda la lectura por entrada analógica con una recta configurable (`BATTERY_ENABLED 1`) | Integridad (no informar un dato que no se midió), Configurabilidad |
| Configuración en `config.h` con `#ifndef`, y valores locales en un archivo fuera del repositorio | Configurabilidad, Secretos |
| El collar no tiene credenciales ni claves: no hay nada que proteger en el repositorio ni en Wokwi | Secretos |
| Los registros informan secuencia, estado del fix, antigüedad, batería y contadores por causa (`rx_desc`, `crc_malo`, `tx_fall`, `cmd_rech`, `cmd_rep`). No escriben coordenadas como texto | Diagnóstico |
| Tres entornos de compilación con versiones fijas de plataforma y librerías | Reproducibilidad |

### Lo que la variante le pide al collar

"Hacer sonar el collar y saber si la orden fue recibida" se resuelve entre el frontend, el backend,
la unidad y el collar. Al collar le tocan dos cosas: sonar de forma que sirva para ubicar a la
mascota, y contestar `ACK OK` solo después de haber activado el aviso. "Qué tan reciente es la última
posición" depende de que `FIX_AGE` sea correcto. La extensión del grupo no agrega TLV ni comandos
propios (`0x40` a `0x4F`): el collar usa la trama común sin cambios, con `ESCUCHA_CONTINUA` = 1 y
`MODO_AHORRO` = 0.

### Watchdog y reintentos

El watchdog no es un reintento ni transmite nada. Es un temporizador del microcontrolador: si el
`loop()` pasa 8 s sin alimentarlo, el Nano se reinicia. El plazo es fijo y solo importa que sea mucho
mayor que la vuelta más lenta del `loop()` (unos 70 ms, lo que dura una transmisión).

Ningún tiempo de recuperación del collar crece con los intentos, porque ninguno puede saturar a la
unidad:

| Situación | Qué sale al aire | Por qué no hace falta una espera creciente |
| --- | --- | --- |
| Reinicio por watchdog, aun repetido | Una telemetría al arrancar y luego una por intervalo | Un bucle de reinicios produce como mucho una trama cada 8 s, menos que el tráfico normal de un reporte cada 5 s que la especificación admite |
| La radio rechaza una telemetría (reintento a 1 s) | Nada: la trama no salió | El reintento es local, entre el micro y el módulo |
| Reinicialización de la radio (cada 5 s) | Nada | Es una reconfiguración por SPI |
| Comando sin confirmar | Lo que la unidad decida reenviar | Los reintentos de comandos los hace la unidad (3, cada 1 s); el collar solo contesta cada uno con un ACK |
| Telemetría perdida | Nada extra | El collar nunca retransmite telemetría: la siguiente reemplaza a la perdida |

Una espera creciente sirve cuando el que reintenta ocupa un recurso compartido cada vez que insiste.
Acá eso solo lo hace la unidad con los comandos, y la especificación ya le pone el tope de 3.

### Ruta del GPS simulado, GPX y simulador de la cátedra

- La consigna pide, en "Hardware y simulación" (sección 3 de
  [`docs/TP_FINAL_CONSIGNA_v1.4.md`](../../docs/TP_FINAL_CONSIGNA_v1.4.md), línea 55), que el collar
  genere NMEA "a partir de una ruta pregrabada".
- La misma consigna lista, en "Recursos que provee la cátedra" (sección 9, línea 181), un "simulador
  de dispositivos (`lora-unit`, con `--chaos`) y una ruta GPX de ejemplo". La tabla de la sección 2
  (línea 18) aclara para qué es ese simulador: "permite probar el backend y el frontend sin
  hardware". No es Wokwi ni reemplaza al collar.
- Ninguno de los dos está en el repositorio ni en la documentación pública de Ovenbird. Hay que
  pedírselos a la cátedra.
- Mientras tanto la ruta del collar es propia: 6 puntos en un lugar público, en `kDefaultRoute` de
  [`lib/nmea_route/nmea_route.cpp`](lib/nmea_route/nmea_route.cpp). El primero es el punto de los
  vectores oficiales. Un GPX es una lista de puntos con latitud y longitud: si la cátedra lo entrega,
  se pasan sus puntos a esa tabla, en grados × 10⁶, y no cambia nada más.

### Uso del canal y consumo

Con SF7, 125 kHz y CR 4/5 una telemetría de 23 bytes ocupa el aire unos 62 ms, y un ACK unos 41 ms.
Con un reporte cada 10 s el collar ocupa el canal alrededor del 0,6 % del tiempo.

Estimación de consumo, con valores típicos de las hojas de datos y **sin medir**: el Nano unos 20 mA,
el NEO-6M unos 40 mA y el SX1278 en recepción unos 11 mA. La transmisión pesa poco porque dura menos
del 1 % del tiempo. El total ronda los 70 mA, unas 14 horas con una batería de 1000 mAh. Lo que más
gasta es el GPS y la recepción continua, que la variante exige para que el aviso suene en el acto;
reducirlo es el tema de la variante de ahorro de energía (Grupo 1) y queda fuera de este collar.

## Cómo pasar a hardware real

`pio run -e nano_real` usa el SX1278 con la librería `LoRa` y el NEO-6M por `SoftwareSerial`.
Compila, pero no se probó. A tener en cuenta antes de cablear:

- El Ra-01 trabaja a 3,3 V y el Nano a 5 V: las líneas del Nano hacia el módulo necesitan adaptación
  de niveles, y el módulo necesita un regulador de 3,3 V propio (el pin de 3,3 V del Nano no entrega
  la corriente de una transmisión).
- Verificar los pines de `config.h` contra el cableado. `MOSI`, `MISO` y `SCK` son fijos en el Nano
  (D11, D12, D13).
- Para informar la batería: divisor resistivo en A0, `BATTERY_ENABLED 1` y calibrar
  `BATTERY_ADC_EMPTY` y `BATTERY_ADC_FULL`.
- Los Nano con el bootloader viejo pueden quedar en un bucle de reinicios con el watchdog activo:
  en ese caso, `WATCHDOG_ENABLED 0` o actualizar el bootloader.

## Limitaciones conocidas

- **Nada se ejecutó en placa**, y el collar no se conectó con la unidad dentro de Wokwi. La
  validación es la de la tabla de abajo.
- El collar no puede saber si el buzzer realmente sonó: `ACK OK` significa que recibió la orden y
  activó la salida.
- La trama no va cifrada ni firmada. El acuerdo común no define claves para LoRa, así que cualquier
  transmisor con el `DEV_ID` del collar puede mandarle comandos. Corregirlo cambia el protocolo de
  todos los grupos.
- La ventana de idempotencia de 10 s y el intervalo por defecto son decisiones del grupo: la
  especificación dice "mismo `CMD_ID`" y no fija un intervalo inicial.
- El desfase aleatorio hace que el período real varíe ±10 % respecto del configurado.
- El intervalo configurado se pierde si el collar se reinicia (a propósito, ver decisiones).
- No hay contador de reinicios. Un bucle de reinicios por watchdog queda acotado a una trama cada
  8 s, pero uno por otra causa (por ejemplo una batería que cae al transmitir, en placa) no tiene
  freno: haría falta guardar un contador entre reinicios.
- La batería se informa como desconocida: la unidad y el frontend la van a mostrar sin valor.
- El parser de flujo no tiene tiempo máximo entre bytes: un encabezado falso retiene una trama real
  hasta que llegan más bytes. Es el mismo comportamiento que la unidad.
- El fix 2D o 3D sale de la sentencia `GPGSA`. Un módulo que la emita con otro prefijo se informa
  como 2D.
- En `nano_sim` la RAM estática es de 1163 bytes: quedan unos 880 para la pila. Es suficiente para lo
  que hace el firmware, pero no sobra para agregar buffers.

## Qué se validó y cómo

| Qué | Cómo | Estado |
| --- | --- | --- |
| Protocolo, comandos, aviso, telemetría, GPS simulado, consola | 77 pruebas en la PC | Validado |
| Interoperabilidad con la unidad del grupo | Prueba cruzada en la PC, 15 casos | Validado en simulación |
| Pegamento Arduino del entorno de consola | `check_main`, 10 casos con TinyGPS++ real | Validado en la PC |
| Compilación para el ATmega328P | `pio run` en los tres entornos, sin avisos en el código propio | Validado |
| Collar solo en Wokwi (`nano_sim`) | Recorrido manual por el monitor serie, el 2026-11-28: arranque con la trama de reinicio esperada, telemetría periódica con la posición avanzando por la ruta, `find 10` (ACK OK, buzzer y LED 10 s y apagado solo), `find 61` (`PARAMETRO_INVALIDO`), `interval 5`, `req` (ACK y telemetría con `fw=`), llave "GPS sin señal" (`gps=NO` y vuelta a `gps=3D`), `status` | Validado en simulación |
| Líneas `rx` del README en Wokwi (vector oficial, retransmisión, otro grupo, CRC inválido) | Cubiertas por las pruebas de la PC; no formaron parte del recorrido manual | Validado solo en la PC |
| Collar y unidad conectados dentro de Wokwi (`nano_link`, `RadioSim`) | — | **No validado** |
| Radio SX1278, GPS NEO-6M, alcance, consumo | Requiere placa | **No validado** |
| Interoperabilidad con la unidad de otro grupo | Requiere su firmware; solo cambia `COLLAR_GROUP_NUMBER` | **No validado** |

## Para acordar con los otros grupos y la cátedra

1. Intervalo de reporte al encender (hoy 10 s). La especificación no lo fija.
2. Alcance de la idempotencia: "mismo `CMD_ID`" a secas, o también mismo contenido y una ventana de
   tiempo (hoy 10 s).
3. Si se admite el desfase aleatorio del período.

Observación para la unidad del grupo, que no se tocó desde acá: su pantalla calcula "Pos: N s
RECIENTE" con el tiempo desde la última telemetría (`make_ui_input` usa `seconds_since_data`) y no
suma `FIX_AGE`. Un collar sin señal de GPS que sigue transmitiendo se ve como reciente. Hacia BLE el
cálculo es el correcto (`ble_age_seconds`).
