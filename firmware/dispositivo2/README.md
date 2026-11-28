# Firmware de la Unidad (ESP32) — Grupo 4, *Buscar y guiar*

Puente LoRa <-> BLE entre el collar y la app Ovenbird Smart.
Estado: **en construccion**. Este README crece junto con el codigo.

> **Contrato estricto al recibir.** Una trama que incumple la especificacion comun (bits
> reservados en 1, `REINICIO` sin `FW_VERSION`) se descarta, igual que los datos imposibles.
> Una trama rechazada por esto **igual prueba que el enlace esta vivo** (su CRC es valido):
> el collar sigue figurando online y la posicion simplemente envejece. Al ENVIAR la unidad
> aplica la misma regla, asi que un collar o una unidad nuestros nunca producen esas tramas.
> Si la catedra o los otros grupos prefirieran tolerancia, el cambio esta en
> `telemetry_is_plausible()` (dos lineas).
>
> **Alcance de lo que hay hoy.** Lo implementado es la **logica pura** (codecs, estado
> del enlace, puente de comandos, la pieza `Unit` que los une y la consola de
> desarrollo), probada en la PC con `g++` contra **radio y BLE simulados en memoria**.
> Esas pruebas **no equivalen a haber validado el firmware en el ESP32**.
>
> `src/main.cpp`, `platformio.ini` y el proyecto Wokwi **estan escritos pero NUNCA se
> compilaron con el toolchain real del ESP32 ni se corrieron en Wokwi** (el entorno donde
> se desarrollo no podia descargar PlatformIO). Lo unico que se ejecuto es `main.cpp`
> contra un `Arduino.h` **falso** (`make check-main`). Tampoco hay driver de radio LoRa, BLE
> real ni UI: la **integracion con el hardware no esta terminada**, y la app Ovenbird Smart
> todavia **no puede emparejarse** con esta unidad (el BLE es simulado).

## Estado de implementacion

| Modulo | Estado | Donde |
| --- | --- | --- |
| CRC-16/CCITT-FALSE | hecho, con tests | `lib/crc16` |
| Codec de tramas LoRa (decode/encode + validacion en 7 pasos) | hecho, con tests | `lib/frame_codec` |
| Parser de flujo con re-sincronizacion (para RadioSim) | hecho, con tests | `lib/frame_codec/frame_stream.*` |
| `ble_codec` (LOCATION/STATUS/COMMAND/ACK en little-endian, validacion de COMMAND, conversiones LoRa->BLE) | hecho, con tests | `lib/ble_codec` |
| Helpers de bytes (big y little-endian) | hecho | `lib/bytes` |
| `CollarLink` (duplicados, reinicio, online/offline, antiguedad, trazabilidad) | hecho, con tests | `lib/collar_link` |
| `CommandBridge` (ACK real, cola, reintentos, timeouts, mapeo BLE<->LoRa) | hecho, con tests | `lib/command_bridge` |
| `IRadio` + `RadioSim` (radio simulada en memoria, con inyeccion de fallas) | hecho, con tests | `lib/radio` |
| `IBle` + `BleSim` (la "app" simulada: conecta, escribe COMMAND, recibe notificaciones) | hecho, con tests | `lib/ble` |
| `Unit` (une radio -> enlace -> puente -> BLE; un solo `tick()` llama a todos los `poll()`) | hecho, con tests contra los simuladores | `lib/unit` |
| `RadioLoRa` (logica del driver: half-duplex, cola de 4 paquetes, TX sin bloquear con timeout 1 s, `healthy()`/`recover()`) sobre la interfaz `ILoRaChip`, con chip falso | hecho, con tests | `lib/radio/radio_lora.*`, `lib/radio/lora_chip.h` |
| Acceso real al SX1278 con RadioLib (`Sx1278Chip`) | escrito, **sin compilar ni probar** (solo con `UNIT_REAL_HW=1`) | `src/radio_sx1278.cpp` |
| Perfil BLE puro (UUIDs, nombre `OB-XXXX`, version de firmware) y cola de escrituras de la app (`BleWriteInbox`, compartida con `BleSim`) | hecho, con tests | `lib/ble/ble_profile.*`, `lib/ble/ble_inbox.*` |
| BLE real con NimBLE (`BleNimBLE`: servicio, notificaciones, un solo central, re-publicidad al desconectar) | escrito, **sin compilar ni probar** (solo con `UNIT_REAL_HW=1`) | `src/ble_nimble.*` |
| `REQUEST_TELEMETRY` de la unidad (pide la version del collar si no la conoce; 3 intentos, 30 s entre ellos) | hecho, con tests | `lib/unit` |
| Adaptador serie para Wokwi (`Serial2` <-> `RadioSim`) | escrito en `src/main.cpp`, sin probar en Wokwi | `src/main.cpp` |
| Consola de desarrollo: simula la app BLE y un collar por texto (`LineReader`, parser, formato, `DevHost`) | hecho, con tests | `lib/console` |
| `config.h` (DEV_ID, pines, velocidades), `src/main.cpp` (pegamento Arduino), `platformio.ini`, `wokwi.toml`, `diagram.json` | escrito, **sin compilar con el toolchain real** | `include/`, `src/`, raiz |
| Verificacion de `main.cpp` con un `Arduino.h` falso y puertos simulados | hecho (`make check-main`) | `tools/arduino_stub` |
| Interfaz local: modelo puro (texto de pantalla, frescura de la posicion, patron de LED, sonidos) y controlador `Ui` | hecho, con tests | `lib/ui` |
| Pantalla OLED SSD1306, LED y buzzer reales (`src/hw_ui.cpp`) | escrito, **sin compilar ni probar** (Adafruit SSD1306, Wire, LEDC) | `src/hw_ui.cpp` |
| Supervisor (watchdog, salud de la radio y de la memoria, loop lento) y registro de arranques | hecho, con tests | `lib/supervisor` |
| Watchdog de hardware, memoria libre y reinicio reales (`src/hw_system.cpp`) | escrito, **sin compilar ni probar** (`esp_task_wdt_*`, `esp_reset_reason`, memoria RTC) | `src/hw_system.cpp` |

## Como correr las pruebas

Requisitos: `g++` (C++11) y `make`. No hace falta placa ni simulador.

    make test

En Windows, sin `make` ni WSL: `powershell -ExecutionPolicy Bypass -File .\test.ps1`
(hace lo mismo con `g++`, pero **sin** AddressSanitizer/UBSan ni `-Werror`, que no
siempre estan disponibles en MinGW; ese script todavia no se probo en Windows).

Compila `lib/` (logica pura, sin Arduino) con AddressSanitizer y UBSan y corre (al final
tambien `make check-main`, ver abajo):

- el CRC (incluye el vector `"123456789" -> 0x29B1`);
- los **6 vectores oficiales del perfil BLE** (leer y volver a escribir los bytes);
- los **8 vectores oficiales** de la especificacion LoRa: decodifican con los campos
  esperados y, al re-codificarlos, producen exactamente los mismos bytes;
- un caso negativo por cada paso de validacion, TLV desconocidos y fuzzing
  (bytes al azar, tramas truncadas, falsos SYNC);
- las reglas semanticas de la telemetria (FIX, coordenadas, bateria, bits reservados,
  REINICIO sin FW_VERSION, TLV repetido) tanto al recibir como al codificar;
- los simuladores por separado (si uno mintiera, todo lo de arriba daria falsa confianza);
- la unidad completa con simuladores: telemetria oficial -> BLE convertida, `find_me` y
  `set_interval` de punta a punta, ACK real vs. sin respuesta, collar en ahorro, escrituras
  BLE mal formadas, offline/online, vuelta de `millis()` y un test de caos con ASan/UBSan
  donde todo lo que la unidad transmite debe ser una trama valida;
- la consola: parser con entradas hostiles y fuzzing, formato de texto, armado de lineas
  desde el puerto serie, y la consola manejando la unidad completa;
- `check-main`: ejecuta `setup()`/`loop()` de `src/main.cpp` con un `Arduino.h` falso, puertos
  serie simulados y reloj controlado. Comprueba el **pegamento** (mover bytes, armar lineas,
  vaciar la radio, offline). No prueba hardware ni la compilacion con el Arduino real;
- el estado del enlace: duplicados, reinicios (incluido uno invalido), perdidas,
  desorden, vuelta de `SEQ` y de `millis()`, online/offline y antiguedad saturada.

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
| Posicion sin fix: lat/lon/ts en 0 hacia BLE | Interoperabilidad (perfil BLE v1) |
| Conversiones con aritmetica de 64 bits y saturacion (nunca "dan la vuelta") | Estabilidad |
| `CollarLink` no lee el reloj: recibe `now_ms` y resta uint32 sin signo (sigue bien cuando `millis()` da la vuelta) | Estabilidad, Verificabilidad |
| Duplicados: se comparan contra los ultimos 4 SEQ; un REINICIO borra el historial, la referencia de secuencia anterior y el intervalo conocido | Integridad, Trazabilidad |
| Toda trama con CRC valido (aun duplicada o con datos imposibles) prueba que el enlace vive; solo las aceptadas actualizan el dato | Tolerancia a fallas de enlace |
| `CollarLink` **valida antes de aplicar efectos**: una trama REINICIO invalida no borra historial, intervalo ni version (no deja el estado a medio reiniciar) | Integridad, Recuperacion, Estado seguro |
| Contadores de aceptadas, duplicadas, invalidas, perdidas y desordenadas | Trazabilidad, Diagnostico |
| ACK real: `submit()` nunca responde ok; solo rechaza (2 invalido, 1 cola llena). El ok sale unicamente con el ACK del collar; si no contesta, 3 | Tolerancia a fallas de enlace, Estado seguro |
| Reintentos acotados (3) repitiendo el mismo CMD_ID; el collar es idempotente | Eficiencia, Integridad |
| Timeout con tope duro y piso de 60 s; un collar en ahorro espera su ventana en vez de rendirse a los pocos segundos | Tolerancia a fallas de enlace, Interoperabilidad |
| El puente pide transmitir/notificar via `IBridgeOutput`, sin radio ni BLE reales | Independencia, Verificabilidad |
| `IRadio` es una interfaz de **bytes**, no de tramas: la unidad siempre pasa lo que lee por `FrameStream`, asi sirve igual para el flujo serie de `RadioSim` que para los paquetes de `RadioLoRa` | Modularidad, Independencia del hardware |
| `Unit::tick(now_ms)` es el unico lugar que llama a los `poll()` y no lee el reloj ni toca hardware | Verificabilidad, Recuperacion (offline, reintentos y timeouts no dependen de que el integrador se acuerde) |
| Trabajo acotado por vuelta del loop (maximo 8 lecturas de radio y 4 escrituras BLE) | Estabilidad (un flujo de bytes sin fin no deja sin tiempo al resto) |
| Si la radio no acepta una trama, se cuenta (`radio_tx_failed`) y el comando termina en "sin respuesta" (3): nunca queda pendiente | Tolerancia a fallas, Estado seguro |
| Escritura BLE de largo != 5: nunca se ejecuta; si trae al menos un `cmd_id` se contesta "no soportado" (2) para que la app no espere | Entradas no confiables, Estado seguro |
| `STATUS.seq` es un contador propio que sube en cada publicacion (no copia el `SEQ` del collar), asi un reinicio del collar no hace que la nube descarte datos | Interoperabilidad (spec §4.4) |
| `LOCATION` y `STATUS` tienen un valor inicial valido ("sin posicion", bateria desconocida) desde el primer `tick()`; al conectarse la app se reenvian los ultimos valores | Interoperabilidad (perfil BLE v1), Recuperacion |
| Sin app conectada no se publica nada periodico; con app, `STATUS` se refresca cada 10 s para que `age_s` no quede viejo | Eficiencia (decision a confirmar, ver limitaciones) |
| `main.cpp` es solo pegamento (mueve bytes entre puertos y logica); todo lo que decide algo vive en `lib/` y se prueba en la PC | Verificabilidad, Independencia (se reduce lo que solo se puede probar en placa) |
| Como Wokwi no simula Bluetooth, la app y el collar se manejan por texto desde el monitor serie (`DevHost`). Los comandos que fingen ser el collar (`tel`, `reboot`, `ack`, `rx`) se pueden apagar (`ALLOW_COLLAR_SIM 0`) | Verificabilidad, Seguridad (en produccion nada puede inyectar tramas) |
| La consola puede mandar valores invalidos a proposito (`find 61`, `cmd 9 7 1`): quien los rechaza es la unidad, no la consola | Entradas no confiables (se prueba el rechazo real) |
| Lineas de consola con tope fijo (96): una mas larga se descarta entera, nunca se trunca ni desborda | Estabilidad, Entradas no confiables |
| Trabajo acotado por vuelta del loop tambien en los puertos (maximo 64 bytes de cada uno) | Estabilidad |
| El primer `CMD_ID` de LoRa sale de `esp_random()` en cada arranque (el collar ignora un CMD_ID repetido) | Interoperabilidad, Recuperacion tras reinicio |
| `config.h` sin secretos (la unidad no habla con la nube); valores locales en `include/config_local.h`, fuera del repositorio | Secretos, Configurabilidad |
| La pantalla muestra: estado del collar (ONLINE/OFFLINE/SIN DATOS), antiguedad de la posicion con una palabra (RECIENTE/VIEJA/MUY VIEJA), GPS, bateria, senal, y la ultima orden (enviando / CONFIRMADA / SIN RESPUESTA...) | Requisito de la variante: estado del collar, frescura y confirmacion visibles en la unidad |
| "Reciente" no usa un numero fijo: es menos de la mitad de `T_offline` (que ya depende del intervalo y del modo ahorro) | Configurabilidad: se adapta solo a cualquier intervalo o collar en ahorro |
| La pantalla se redibuja solo si el texto cambio y como mucho 2 veces por segundo; ademas se repinta cada 10 s aunque no cambie | Estabilidad (el I2C es lento y no debe quitarle tiempo a la radio) y Recuperacion (si el display se desconecta y vuelve, se arregla solo) |
| El OLED es opcional: antes de dibujar se comprueba que conteste y el bus tiene un tope de espera de 20 ms | Tolerancia a fallas, Estado seguro (sin OLED la unidad sigue igual) |
| Un solo LED: fijo = collar online con posicion reciente y fix; parpadeo lento = online pero la posicion envejece o no hay fix; parpadeo rapido = offline o sin datos. El pin solo se escribe cuando cambia | La unidad tiene un LED; Eficiencia |
| Sonidos: 1 pitido = orden confirmada; 3 = orden rechazada/ocupada/sin respuesta; 1 largo = collar offline, como mucho una vez por minuto (un enlace inestable en el borde del alcance no debe pitar sin parar); volver online NO suena (se ve en pantalla y LED); una trama erronea tampoco. Todos finitos (< 1,5 s) y con tope duro; nada suena al arrancar; se puede silenciar (`UI_BUZZER_ENABLED 0`) | Estado seguro (nunca queda sonando), Configurabilidad |
| Watchdog de hardware de 10 s alimentado por el Supervisor en cada vuelta del loop. Si el programa se cuelga, la placa se reinicia sola | Recuperacion, Estabilidad |
| Radio con fallas: tras 3 envios fallidos seguidos (o si el autodiagnostico del modulo falla) se reinicializa solo el modulo, con 5 s de pausa entre intentos. Despues de 3 intentos sin exito se reinicia toda la unidad. Un envio bueno borra los intentos | Recuperacion (primero lo mas barato) y Estado seguro (no insistir para siempre) |
| Solo cuentan las fallas posteriores al ultimo intento de recuperacion | Evita reintentar sin parar por una racha vieja cuando nadie vuelve a transmitir |
| Memoria libre por debajo de 20 KB en 3 revisiones seguidas (cada 10 s) -> reinicio controlado. Una bajada pasajera no reinicia | Estabilidad (uso acotado de recursos): reiniciar antes de quedarse sin memoria |
| El firmware propio no usa memoria dinamica (buffers fijos); la vigilancia cubre las librerias de Arduino y de BLE | Estabilidad |
| Anti-bucle de reinicios: un registro en memoria RTC cuenta los reinicios "rapidos" seguidos (la corrida anterior duro menos de 60 s). Con 3 o mas, la unidad entra en MODO DEGRADADO: sigue funcionando pero ya no se reinicia por memoria ni radio | Estado seguro y predecible: un bucle de reinicios con buzzer y radio cortada es peor que una unidad degradada |
| Se registra la causa del reinicio y el ultimo motivo pedido por el firmware; se imprime al arrancar. Nunca incluye datos del usuario | Diagnostico, Secretos |
| Se cuentan los loops lentos (mas de 500 ms) y el mayor tiempo de vuelta | Diagnostico: un loop lento deja a la radio sin leer |
| La regla "datos absurdos" vive en un solo lugar (`telemetry_is_plausible`) y la usan `CollarLink` y `ble_codec` | Modularidad (sin duplicacion) |

### Reglas semanticas de la telemetria (decisiones de diseno del equipo)

La especificacion fija el formato (`LAT/LON = 0` si `FIX = 0`, `BAT` 0-100 o `0xFF`,
bits 5-7 de `FLAGS` en 0, `FW_VERSION` obligatorio con `REINICIO = 1`) pero **no dice
que hacer cuando el collar lo incumple**: su orden de validacion son solo los 7 pasos
estructurales. Lo que sigue lo decidimos nosotros; no es un requisito de la catedra.

La idea general: **rechazar lo imposible, contradictorio o que incumple el contrato**
(no mostrarle al usuario una posicion en la que no se puede confiar) y **tolerar solo lo
que la especificacion manda ignorar** (TLV desconocidos, largos inesperados en TLV conocidos). Rechazar una trama *no* hace pensar que el
collar esta caido: su CRC era valido, asi que cuenta como "esta vivo".

| Caso al RECIBIR | Decision | Por que (requisito no funcional) |
| --- | --- | --- |
| `FIX` = 3 | Rechazar | Valor inexistente en LoRa. Integridad |
| `FIX` = 0 con LAT/LON distintos de 0 | Rechazar | La trama se contradice; no se confia en su contenido. Integridad |
| `BAT` fuera de 0-100 y distinto de `0xFF` | Rechazar | Regla simple y uniforme: un campo fijo con valor imposible descarta la trama. Costo conocido: se pierde esa ubicacion. Integridad, Verificabilidad |
| LAT/LON fuera de rango con `FIX` = 1 o 2 | Rechazar | Posicion imposible. Integridad |
| Bits reservados de `FLAGS` (5-7) en 1 | **Rechazar** (cuenta en `reserved_flag_frames`) | La especificacion los fija en 0. Un emisor que incumple el contrato pudo interpretar mal el resto de la trama: mejor perder esa posicion que mostrarla como cierta. Ademas el defecto se ve en la primera prueba cruzada entre grupos en vez de quedar oculto. Integridad, Interoperabilidad (comprobacion), Diagnostico |
| `REINICIO` = 1 sin `FW_VERSION` | **Rechazar** (cuenta en `reboot_without_fw_frames`) | La especificacion exige el TLV. Rechazar sin ningun efecto: no se limpia el historial ni el intervalo. Costo conocido: un collar que siempre lo omite pierde sus 3 tramas de reinicio y luego funciona normal. Integridad |
| Respuesta a `REQUEST_TELEMETRY` sin `FW_VERSION` | No se comprueba | La unidad no distingue esa telemetria de una normal; solo se rechaza un REINICIO sin FW. **Limitacion** |
| Version de firmware | La de la ultima trama aceptada que la trajo | Toda trama REINICIO aceptada la trae, asi que tras un reinicio se actualiza sola. Integridad |
| TLV conocido repetido | Gana el **ultimo**; sin rechazar | La especificacion no lo define; caso que un collar bien hecho no produce. Se documenta para que sea predecible. Verificabilidad |
| TLV conocido con largo distinto al esperado | Se ignora | Igual que los desconocidos. Interoperabilidad |
| `ACK` con `RESULT` fuera de 0-3 | Se decodifica; `ble_result_from_lora_ack` lo mapea a 2 | Un collar mas nuevo podria definir otro; la app recibe un error, nunca un "ok" falso |

Al **ENVIAR** somos estrictos (lo que se produce nunca debe obligar al otro a tolerar):
`encode_telemetry` aplica exactamente la misma regla que el receptor
(`telemetry_is_plausible`); `encode_command` controla `PLEN` y capacidad; `encode_ack` solo emite
resultados 0-3. En todos los casos devuelven 0 bytes.

## Como probarlo en Wokwi (escrito, SIN verificar)

Nada de esto se corrio todavia en Wokwi ni en una placa. Es lo que deberia funcionar:

1. En VS Code: extensiones **PlatformIO IDE** y **Wokwi Simulator** (esta ultima pide una
   licencia gratuita desde `F1 -> Wokwi: Request a New License`).
2. Compilar: `pio run -e esp32dev` (genera `.pio/build/esp32dev/firmware.bin`).
3. `F1 -> Wokwi: Start Simulator`. En la terminal serie aparece
   `Unidad Grupo 4 lista (DEV_ID 0x0401). Escribi help.`
4. Probar, por ejemplo:

        connect              la app se conecta (se publican LOCATION y STATUS)
        tel 1 2 85           el collar manda telemetria: aparece LOCATION y STATUS
        find 10              la app pide hacer sonar el collar: sale una trama por UART2...
        ack 1 2 0            ...y recien cuando el "collar" confirma llega COMMAND_ACK ok
        find 61              fuera de rango: la unidad responde "NO SOPORTADO" sin usar la radio
        status               contadores internos

   `rx <bytes hex>` permite inyectar tramas crudas (por ejemplo con CRC invalido) para ver
   como se descartan.
5. Para conectar un collar de verdad (el Nano de otro grupo) cruzar en `diagram.json`
   `esp:RX2`/`esp:TX2` con el TX/RX del Nano a 115200 8N1.

Si algo no compila con el toolchain real (por ejemplo el `#include <esp_system.h>` que usa
`esp_random()`, o los nombres de `Serial2.begin`), es **esperable**: nunca se probo ahi.

### Que deberias ver con la interfaz (en Wokwi)

- Al arrancar: OLED con `COLLAR SIN DATOS`, LED parpadeando rapido, sin sonido.
- `connect` y `tel 1 2 85`: `COLLAR ONLINE`, `Pos: N s RECIENTE`, `GPS:3D Bat:85%`, `App: conectada`, el LED queda fijo, sin sonido (volver online no suena).
- `find 10` + `ack <id> 2 0`: `Buscar: enviando...` y despues `Buscar: CONFIRMADA` con 1 pitido. Sin `ack`, a los pocos segundos `SIN RESPUESTA` con 3 pitidos.
- Dejar pasar el tiempo sin `tel`: `Pos: ... VIEJA` y luego `COLLAR OFFLINE` con 1 pitido largo.

El `diagram.json` ya incluye OLED (SDA 21, SCL 22), LED (GPIO 2) y buzzer (GPIO 25). Los
nombres de pines de las partes de Wokwi son **a verificar**: si Wokwi marca un error de
conexion, corregilos desde su editor.

Al arrancar se imprime `arranque: causa=encendido reinicios_rapidos=0 ultimo_motivo=0`, y `status`
agrega una linea `supervisor: loops_lentos=... max_loop=...ms heap_min=... radio_recup=...`.
Wokwi no sirve para probar el watchdog ni los reinicios por memoria: eso se prueba con los tests
(`test_supervisor`) y, en la placa real, desconectando la radio.

### Proyecto Wokwi publico: no poner datos privados

Los proyectos gratuitos de Wokwi son **publicos**. Este repositorio no contiene claves ni
identificadores reales (la unidad no habla con la nube). Antes de publicarlo: no copiar
ahi `include/config_local.h`, ni UUID/MAC/claves reales de dispositivos, ni nombres
personales en `author`. El `DEV_ID` de prueba (`0x0401`) es un valor de simulacion.

## Como pasar a hardware real

`Unit`, `Ui` y `Supervisor` no saben si debajo hay hardware o simuladores. `main.cpp` tiene DOS modos
(`UNIT_REAL_HW` en `config.h`):

| | `esp32dev` (por defecto) | `esp32real` |
| --- | --- | --- |
| Radio | `RadioSim` por UART2 (Wokwi) | `RadioLoRa` + `Sx1278Chip` (RadioLib) |
| Bluetooth | `BleSim` | `BleNimBLE` |
| Consola `tel`/`ack`/... | si (`ALLOW_COLLAR_SIM` 1) | **no** (se fuerza 0; con 1 no compila) |

Compilar la placa real: `pio run -e esp32real`. **Nunca se compilo**: RadioLib 6.6.0 y NimBLE-Arduino 1.4.1
son versiones sin verificar y los nombres de la API se escribieron de memoria.
Antes de cablear, verificar los pines `LORA_CS_PIN/DIO0/RST` de `config.h` contra la placa.

Decisiones de diseno del driver (`RadioLoRa`), por requisito no funcional:
- **Half-duplex y sin bloquear nunca** (rendimiento/fiabilidad): enviar arranca la transmision y el
  `loop()` sigue; si no termina en 1 s se da por fallida y se vuelve a escuchar. Un paquete que ya
  llego se guarda antes de pasar a transmitir.
- **Cola de 4 paquetes de hasta 64 B, sin malloc** (memoria acotada): si se llena se pierde el mas
  nuevo y se cuenta (`rx_overflow`). CRC fisico malo o paquete demasiado largo: se descarta y se cuenta.
- **`healthy()`/`recover()`** reales (autotest del registro de version del chip y reconfiguracion):
  el `Supervisor` los usa para recuperar una radio muerta antes de reiniciar la placa.

Decisiones del BLE:
- La cola de escrituras de la app (`BleWriteInbox`) es la misma que usa `BleSim`, sin bloqueos propios;
  `BleNimBLE` la rodea con una seccion critica (la pila BLE corre en otra tarea). Asi la cola se prueba
  en la PC y lo no probado es una linea.
- Un solo central: si llega un segundo se lo desconecta; al caerse el conectado se descartan sus
  escrituras pendientes y se vuelve a publicitar.
- Nombre `OB-` + ultimos 4 hex **en mayuscula** del UID (MAC Bluetooth). Mayuscula/minuscula: a confirmar.
- La caracteristica `FW_VERSION` informa el firmware **de la unidad** (`UNIT_FW_*`, hoy 1.0.0), no el del
  collar. A confirmar con la catedra.

## Limitaciones conocidas

- `decode_frame` valida solo la **forma** de la trama. La semantica de los datos
  vive aparte, en `telemetry_is_plausible` (una sola regla, usada por `CollarLink` y
  por `ble_codec`); quien integre debe pasar cada telemetria por `CollarLink`.
- La validacion semantica no cubre `FIX_AGE` ni la coherencia entre campos mas alla de
  lo listado arriba.
- El parser de flujo no tiene timeout entre bytes: un encabezado falso con `LEN`
  grande retiene una trama real hasta completar `LEN` bytes. Con `RadioLoRa` no
  aplica (entrega paquetes completos); con `RadioSim` se resuelve al llegar mas bytes.
- `CommandBridge` mantiene un solo comando en vuelo y una cola de 4. Los tiempos
  (3 reintentos cada 1 s; ventana de 700 ms para collares en ahorro; piso de 60 s)
  son decisiones de diseño a validar con el equipo y la catedra: la especificacion
  no los fija del todo.
- Anti-repeticion limitada: solo se recuerdan los ultimos 4 SEQ. Una trama capturada
  y repetida mas tarde con un SEQ viejo se acepta (y se cuenta como `out_of_order`).
  Rechazar los SEQ "hacia atras" podria dejar la unidad trabada si el collar se
  reinicia y se pierden sus 3 tramas con REINICIO, asi que no se hizo. Una solucion
  real requiere firmar las tramas, que cambia el protocolo comun.
- Con REINICIO=1 se borra el historial en cada una de las 3 tramas, asi que una de
  ellas repetida se acepta dos veces (inofensivo: el mismo dato).
- Hay que llamar a `Unit::tick(millis())` **en cada vuelta del `loop()`**: de eso dependen
  online/offline, antiguedad saturada, reintentos y timeouts. `tick()` ya llama a todos los
  `poll()` (probado con simuladores), pero como `main.cpp` todavia no existe, que de verdad
  se llame periodicamente en el ESP32 **no esta verificado**: es un requisito para quien integre.
- `RadioSim` y `BleSim` modelan el **contrato** que la unidad debe cumplir (que se publique,
  que no se pierdan escrituras, que sin conexion no haya notificaciones), no el
  comportamiento de un SX1278 ni de un celular reales. Que `Unit` pase con ellos no
  garantiza que pase con el hardware.
- `kStatusRefreshMs` (10 s) y los topes por vuelta del loop son decisiones de diseño: la
  especificacion no fija una frecuencia de refresco de `STATUS`. A confirmar con la catedra.
- `main.cpp` usa `esp_random()` de `<esp_system.h>`: en versiones nuevas del framework (IDF 5)
  puede requerir `<esp_random.h>`. `platformio.ini` fija `espressif32@6.9.0`, pero no esta
  verificado.
- `src/hw_ui.cpp` soporta la API de LEDC de arduino-esp32 2.x y 3.x (se elige con `ESP_ARDUINO_VERSION_MAJOR`); el error de compilacion en Wokwi web (que usa 3.x) lo mostro. La rama 2.x y la libreria Adafruit SSD1306 siguen sin probarse.
- `src/hw_system.cpp` soporta `esp_task_wdt_init` de ESP-IDF 4.4 (arduino-esp32 2.x) y 5 (3.x, con estructura y `esp_task_wdt_reconfigure` si el core ya lo inicio). Tampoco se verifico que el loop de Arduino pueda registrarse con `esp_task_wdt_add(nullptr)` ni que la memoria `RTC_NOINIT_ATTR` conserve el registro entre reinicios.
- `Sx1278Chip` (RadioLib) y `BleNimBLE` (NimBLE) nunca se compilaron ni se probaron con hardware. La logica que los usa (`RadioLoRa`, `BleWriteInbox`, `ble_profile`) si esta probada en la PC con un chip falso. Cosas a verificar con placa: DIO0 por polling, tiempos reales de TX/RX, el autotest del registro 0x42, que `onWrite` entregue el valor completo, la sintaxis de `onConnect` (1.4.x), los intervalos de publicidad.
- Wokwi **no** simula LoRa SX1278 ni BLE: el modo `esp32real` solo se puede probar con la placa.
- `REQUEST_TELEMETRY`: la unidad lo envia tras una telemetria ACEPTADA si no conoce la version del collar (max 3 veces, 30 s entre intentos). Su ACK lo consume la unidad y no llega a la app. En Wokwi, `tel` hace que salga ese pedido por Serial2 porque el collar de desarrollo solo manda FW al reiniciarse (como el vector oficial).
- La consola de desarrollo no reemplaza a la app real; el BLE real (`BleNimBLE`) existe pero sin probar.
- Una escritura BLE vacia (largo 0) se descarta sin respuesta, y no frena a las siguientes.
- `ble_codec` valida el FORMATO de los bytes BLE, no el comportamiento de un
  celular real conectado. BLE y el hardware real no se pueden validar sin placa.
- El campo `ts` de LOCATION lo aporta quien llama; la unidad no tiene reloj con
  fecha, asi que lo normal sera 0 (desconocido). A confirmar con la catedra.

## Que se valido y como (sin placa fisica)

La consigna permite desarrollar en simulacion y usar el hardware real para validar. No hubo placa disponible,
asi que esta es la validacion real, y lo que queda pendiente se dice de forma explicita.

| Que | Como se valido | Estado |
| --- | --- | --- |
| Protocolo LoRa (trama, CRC, vectores oficiales), perfil BLE (vectores oficiales), enlace, puente de comandos, UI, supervisor, driver LoRa (logica) | Pruebas automaticas en la PC (`make test` / `test.ps1`), con sanitizers; mutaciones en las partes criticas | Validado |
| Sistema de punta a punta (unidad + consola que simula app y collar) | Wokwi (proyecto publicado, ESP32 + OLED + LED + buzzer). Recorrido manual: telemetria, duplicados, perdidas, CRC malo, comandos confirmados / sin respuesta / invalidos, offline y reconexion | Validado en simulacion |
| Compilacion con el toolchain real de ESP32 | `pio run -e esp32dev` (arduino-esp32 2.x) y Wokwi (3.x): compilan | Validado |
| Compilacion de la placa real (RadioLib 6.6.0 + NimBLE 1.4.1) | `pio run -e esp32real`: compila | Validado (solo compilacion) |
| Comportamiento con SX1278 real (SPI, DIO0, tiempos, alcance) y BLE real (publicidad, notificaciones, un solo central, con un celular) | Requiere placa | **NO validado** |

Uso de memoria (compilacion de PlatformIO, ESP32 de 320 KB de RAM y 1,3 MB de flash de aplicacion):

| Entorno | RAM estatica | Flash |
| --- | --- | --- |
| `esp32dev` (simulado) | 7,4 % (24 KB) | 24,9 % (327 KB) |
| `esp32real` (con RadioLib y NimBLE) | 11,8 % (38 KB) | 50,9 % (667 KB) |

En ejecucion (Wokwi) la memoria libre minima observada fue de unos 319 KB; la unidad no usa memoria dinamica en sus
estructuras, por lo que no crece con el tiempo (requisito de estabilidad y recursos acotados).

## Puente simulado a Ovenbird Cloud (solo simulacion, Wokwi)

Wokwi no simula Bluetooth, asi que la app Ovenbird Smart no puede hablar con la unidad simulada. Para
recorrer el flujo completo (collar -> unidad -> nube -> backend -> frontend) la unidad puede hacer, **solo en
simulacion**, el papel de la app: `lib/cloud` (logica pura, con tests) + `src/cloud_http_esp32.*` (WiFi/HTTPS).
El firmware real **no** lleva esto: la unidad real nunca habla con la nube.

```
lo que la unidad publica por BLE  --> POST /v1/ingest                      (reportes, max 1/s)
GET /v1/bridge/commands            --> COMMAND en BleSim --> unidad --> LoRa --> collar
ACK REAL de la unidad              --> POST /v1/bridge/commands/{id}/ack   (nunca un ok optimista)
```

**Como usarlo (Wokwi web o `pio run -e esp32cloud`)**
1. En `config.h` poner `#define CLOUD_SIM 1` (en PlatformIO ya lo hace el entorno `esp32cloud`).
2. Con las credenciales del grupo, **desde tu PC** y con un UID de PRUEBA inventado: crear un codigo
   (`POST /v1/pairing/codes`) y canjearlo (`POST /v1/app/pair` con `productId: "ob.lora.unit"`). La respuesta trae `bridgeToken`.
3. En el monitor serie de Wokwi: `cloud token <bridgeToken>`. `cloud status` muestra el estado y `cloud off` apaga y borra el token.
4. Cargar telemetria con la consola (`tel 1 2 85`) y ver el dispositivo en Ovenbird / el backend / el frontend. Los comandos
   `find_me` y `report_interval_s` hechos desde la nube pasan por LoRa simulado y se confirman con el ACK del collar.

**Decisiones segun requisitos no funcionales**
| Requisito | Decision |
|---|---|
| Secretos | El token **no esta en el codigo ni en el proyecto de Wokwi (publico)**: se carga por la consola, vive en RAM y se borra con `cloud off`. La logica nunca lo ve (lo guarda `IHttp`), asi que no puede imprimirlo. Usar un dispositivo de prueba descartable (UID inventado) y revocarlo despues. |
| Estabilidad / no bloquear | HTTP asincrono (`IHttp`): el trabajo lento corre en una tarea aparte; `loop()` sigue atendiendo radio y watchdog. Timeouts de 6 s. |
| Memoria acotada | Sin cola de reportes: si la nube tarda se envia el ULTIMO estado. Buffers fijos, sin `malloc` en la logica. |
| Recuperacion | Ante red o plataforma caida: espera creciente 2 s -> 60 s; vuelve sola. WiFi se reconecta solo. |
| Estado seguro | Token rechazado (401/403) -> el puente se **apaga** en vez de insistir. |
| Trazabilidad | `seq` = hora Unix (NTP), siempre creciente aunque se reinicie la placa (la plataforma descarta `seq` repetidos); `ts` en cada reporte. Sin hora tras 20 s: `seq` propio y sin `ts`. |
| Integridad / entradas no confiables | Lo que llega de la nube se valida: el id del comando solo admite `[A-Za-z0-9-_.:]` (va dentro de una URL), el resto se rechaza; los valores los vuelve a validar la propia unidad. Un reporte rechazado (4xx) se descarta, no se reenvia en bucle. |
| Limites de la plataforma | Maximo 1 reporte/s; 429 y 5xx se tratan como falla con espera. |
| Seguridad del transporte | **Limitacion**: sin `CLOUD_CA_CERT` el cliente HTTPS NO valida el certificado del servidor (`setInsecure`). Aceptable solo en simulacion y con un token de prueba. Para validar, definir `CLOUD_CA_CERT` (PEM del certificado raiz) en `config_local.h`. |

**Que NO esta validado**: el glue WiFi/HTTPS (`src/cloud_http_esp32.cpp`) esta escrito pero **no fue compilado ni corrido** (sin toolchain
de ESP32 donde se escribio): compilar con `pio run -e esp32cloud` y probar en Wokwi. Tampoco se sabe si el WiFi simulado de Wokwi
acepta TLS/NTP sin problemas. La logica (JSON, estado, reintentos, comandos) si esta cubierta por tests en la PC (`test_cloud`).

**Supuestos sobre la API (la documentacion no declara los esquemas; ver "Preguntas para la catedra")**: respuesta de
`GET /v1/bridge/commands` con `id` (o `commandId`) y `dps` (`find_me`, `report_interval_s`); `GET .../commands?wait=0` significa "no esperar";
`location` con `fix:"none"` se envia con lat/lon 0.

## Preguntas para la catedra

1. Un grupo que manda bits reservados o REINICIO sin `FW_VERSION`: la unidad **rechaza** la trama. Se acepta o se tolera? (cambio: 2 lineas en `telemetry_is_plausible`).
2. `FW_VERSION` del perfil BLE: version de la unidad o del collar? (hoy: la de la unidad).
3. `ts` de LOCATION: la unidad no tiene fecha; hoy envia 0.
4. Frecuencia de refresco de STATUS (hoy 10 s) y tiempos de reintento/timeout de comandos.
5. Nombre BLE: hex en mayuscula o minuscula.
6. (Puente simulado) Forma exacta de la respuesta de `GET /v1/bridge/commands` y significado de `wait`; si `find_me` es segundos o booleano.
7. (Puente simulado) `location` con `fix:"none"`: se debe mandar lat/lon 0 o no mandar `location`? Y como debe elegir `seq` un dispositivo que se reinicia.

## Wokwi web (paquete plano)

`python tools/make_wokwi_package.py` genera `wokwi_package/` con todo en una sola carpeta (`sketch.ino`,
`.h`/`.cpp`, `diagram.json`, `libraries.txt`) para pegar en un proyecto ESP32 de wokwi.com. No se pudo
probar en Wokwi desde donde se escribio: es posible que haga falta algun ajuste en el primer intento.
