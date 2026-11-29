# Firmware — Dispositivo 2 (Unidad: ESP32 + LoRa + BLE)

Puente entre el collar (LoRa) y la app Ovenbird Smart (BLE). Valida la integridad de cada trama antes de traducirla y solo confirma una orden cuando el collar realmente contestó.

**Diseño:** la lógica está separada del hardware, para poder probarla en la PC y simular lo que no hay.
- `lib/`: lógica pura, sin hardware (se prueba en la PC).
- `src/`: la capa fina que toca la placa.

## Módulos

**lib/ (lógica)**
- `crc16`: detecta tramas corruptas.
- `bytes`: lee y escribe big-endian (LoRa) y little-endian (BLE).
- `frame_codec`: arma y desarma tramas LoRa; valida o descarta informando el motivo.
- `frame_stream`: arma tramas desde el flujo serie, tolera ruido y falsos inicios.
- `ble_codec`: convierte al formato BLE y valida los comandos de la app.
- `collar_link`: memoria del collar. Detecta duplicados, pérdidas y reinicios, y decide online u offline.
- `command_bridge`: lleva los comandos de la app al collar, con cola, reintentos y espera del ACK real.
- `radio` y `ble`: interfaces (`IRadio`, `IBle`) con versión simulada y real, para aislar el hardware.
- `unit`: une todo el flujo en una sola llamada (`tick`).
- `ui`: decide qué se muestra en pantalla, LED y buzzer.
- `supervisor`: vigila que no se cuelgue el programa, la radio ni la memoria.
- `console`: consola por el monitor serie que simula la app y el collar.
- `cloud`: **solo simulación.** Hace de app: sube los datos a Ovenbird y baja sus comandos.

**src/ (hardware)**
- `main.cpp`: une los puertos con la lógica. Modo simulado o placa real.
- `hw_ui.cpp`, `hw_system.cpp`: pantalla/LED/buzzer y watchdog/memoria/reinicio reales.
- `radio_sx1278.cpp`: módulo LoRa real (RadioLib). `ble_nimble.cpp`: Bluetooth real (NimBLE).
- `cloud_http_esp32.cpp`: WiFi + HTTPS, solo para el puente simulado.

## Decisiones según requisitos no funcionales

- **Recuperación:** watchdog de 10 s. Si falla la radio, primero se reinicia el módulo y recién tras 3 intentos toda la unidad. El collar vuelve a ONLINE solo. El puente a la nube reintenta con espera creciente (2 a 60 s).
- **Estado seguro:** sonidos finitos con tope de 1,5 s. Ningún comando queda pendiente para siempre. Tras 3 reinicios seguidos, modo degradado. Si la nube rechaza el token, el puente se apaga.
- **Estabilidad:** sin `malloc`, buffers fijos, tiempos tolerantes al desborde del reloj (~49 días), memoria vigilada. RAM medida: 7,4 % (simulado) y 11,8 % (real).
- **Integridad y trazabilidad:** cada trama pasa los 7 controles de la especificación y luego se valida que los datos tengan sentido. Se detectan duplicados y se cuentan aceptadas, duplicadas, inválidas, perdidas y desordenadas. Cada comando se vincula por su `CMD_ID`.
- **Tolerancia a fallas de enlace:** offline tras `T_offline` sin tramas válidas. La antigüedad de la posición se muestra (RECIENTE / VIEJA / MUY VIEJA). Nunca se informa "ok" sin el ACK real.
- **Entradas no confiables:** todo lo que llega por radio, Bluetooth o la nube se valida (largos, rangos, ids con caracteres permitidos).
- **Secretos:** la unidad real no habla con la nube ni maneja credenciales. En simulación, el token del puente se carga por la consola, vive solo en RAM y no está en el código ni en el proyecto público de Wokwi.
- **Verificabilidad y diagnóstico:** unas 300 pruebas automáticas (vectores oficiales de LoRa y BLE, errores, fuzzing). El comando `status` muestra contadores y al arrancar se imprime la causa del reinicio.
- **Interoperabilidad:** parámetros LoRa y trama tal cual acordados. Los TLV desconocidos se ignoran. Las decisiones propias que podrían chocar quedan como preguntas para la cátedra. [Completar: resultado de la prueba cruzada con el collar del grupo 2.]
- **Eficiencia:** reintentos acotados, `STATUS` solo se refresca con la app conectada, la pantalla se redibuja solo si cambió algo.

## Decisiones del grupo "Buscar y guiar"

- **Confirmación real:** "ok" solo cuando llega el ACK del collar; si no contesta tras 3 reintentos, "sin respuesta".
- **Estado visible:** collar (ONLINE / OFFLINE / SIN DATOS), antigüedad de la posición y estado de la orden (enviando / CONFIRMADA / SIN RESPUESTA). Un LED con tres patrones.
- **Buzzer:** suena con orden confirmada, orden fallida y collar que pasa a offline (como mucho una vez por minuto). No suena al volver online.

## Cómo usarlo

**1. Tests en la PC (requiere `g++`)**
`powershell -ExecutionPolicy Bypass -File .\test.ps1` (o `make test`). Debe terminar en `TODOS LOS TESTS OK`.

**2. Simulación en Wokwi**
Proyecto: https://wokwi.com/projects/481884236508053505 Comandos de la consola serie:
- `connect`: conecta la "app".
- `tel 1 2 85`: el collar manda telemetría. Hace falta antes de mandar comandos.
- `find 10` / `interval 30`: órdenes de la app al collar.
- `ack N C 0`: contesta como el collar (los valores los muestra la línea `unidad -> collar`).
- `rx <bytes>`: inyecta una trama cruda. `status`: contadores y estado.

**3. PlatformIO (compilar para la placa)**
`pio run -e esp32dev` (simulado), `-e esp32real` (radio y BLE reales) y `-e esp32cloud` (simulación con puente a Ovenbird).

**4. Conectar Wokwi con Ovenbird (simulación)**
Poner `CLOUD_SIM 1` en `config.h`. En Swagger de la plataforma, con las credenciales del grupo, crear un código (`/v1/pairing/codes`) y canjearlo (`/v1/app/pair`, `productId: ob.lora.unit`, UID inventado). Con el `bridgeToken` obtenido, escribir en la consola `cloud token <bridgeToken>`. `cloud status` muestra el estado y `cloud off` borra el token.

**5. Probar con el collar de otro grupo**
Poner el `DEV_ID` del otro collar en `config.h`. La consola imprime la trama que la unidad envía (`trama (hex): ...`) y `tools/make_frame.py` genera tramas sin Wokwi.

## Limitaciones

- **Hardware real sin validar:** `radio_sx1278.cpp` (LoRa) y `ble_nimble.cpp` (BLE) solo se verificó que compilan. No hubo placa, y la consigna indica que el BLE se prueba en placa real.
- **Wokwi no simula Bluetooth:** el puente a Ovenbird sustituye a la app. Es solo simulación y el firmware real no lo lleva.
- **Collar simulado a mano:** en Wokwi el collar se simula con la consola (`tel`, `ack`). No se pudo unir en un mismo proyecto con el collar del dispositivo 1.
