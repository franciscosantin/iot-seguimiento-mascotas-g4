# IoT — Seguimiento de mascotas (Grupo 4)

## Backend (NestJS)

API REST del grupo bajo `/api/v1`, según el contrato común de [`docs/ESPECIFICACION_INTEROPERABILIDAD_COMPLETA.md`](docs/ESPECIFICACION_INTEROPERABILIDAD_COMPLETA.md) y la extensión de la variante `find-and-guide` en [`docs/EXTENSION_GRUPO_4.md`](docs/EXTENSION_GRUPO_4.md).

### Requisitos

- Node.js 22.12 o superior.
- Docker, para PostgreSQL.

### Levantar en local

```bash
cd backend
npm install             # instala dependencias y genera el cliente de Prisma
cp .env.example .env    # completar los valores
docker compose up -d    # PostgreSQL de desarrollo (5432) y de tests (5433)
npm run db:deploy       # crea las tablas
npm run start:dev
```

- API: `http://localhost:3001/api/v1`
- Documentación interactiva (Swagger): `http://localhost:3001/api/docs`
- Contrato OpenAPI en JSON: `http://localhost:3001/api/docs-json`

### Variables de entorno

Se definen en `backend/.env` (no se sube al repositorio). `backend/.env.example` tiene la lista completa sin valores reales.

| Variable | Descripción | Ejemplo |
| --- | --- | --- |
| `PORT` | Puerto del servidor | `3001` |
| `DATABASE_URL` | Conexión a PostgreSQL | `postgresql://pets:pets@localhost:5432/pets` |
| `JWT_SECRET` | Clave para firmar los tokens de sesión, mínimo 32 caracteres | — |
| `JWT_EXPIRES_IN` | Vigencia del token, en segundos | `3600` |
| `OVENBIRD_URL` | Endpoint de la Cloud API de Ovenbird (solo servidor) | `https://iotplatform.ovenbirdconsulting.com.ar` |
| `OVENBIRD_CLIENT_ID` | Identificador del proyecto en Ovenbird (solo servidor) | — |
| `OVENBIRD_CLIENT_SECRET` | Clave secreta del proyecto en Ovenbird (solo servidor) | — |
| `FIND_ME_TTL_S` | Vigencia del comando `find_me` en Ovenbird, en segundos (`1..3600`) | `330` |

Todas las variables se validan al arrancar (`src/common/config/env.validation.ts`): si falta alguna obligatoria o tiene un valor inválido, el servidor no inicia y el mensaje indica cuál.

> **Ovenbird `allowedOrigins`:** en el proyecto de Ovenbird Cloud deben estar registrados los orígenes del frontend (`http://localhost:3000`, `http://localhost:3001` y URLs de despliegue) para que `@ovenbird/react` funcione en pruebas locales y cruzadas con otros grupos.

### Base de datos

PostgreSQL 17 en Docker (`backend/docker-compose.yml`). El esquema está en `backend/prisma/schema.prisma` y se aplica con migraciones de Prisma. Tablas: `users`, `pets`, `pairing_codes` y `find_me_commands`.

| Comando | Para qué sirve |
| --- | --- |
| `npm run db:deploy` | Aplica las migraciones pendientes |
| `npm run db:migrate` | Crea una migración nueva después de cambiar `schema.prisma` |

El usuario y la clave `pets` del `docker-compose.yml` son valores de desarrollo local. En un despliegue, `DATABASE_URL` apunta a la base real.

### Pruebas

| Comando | Qué corre |
| --- | --- |
| `npm test` | Pruebas unitarias de los servicios, con el repositorio simulado |
| `npm run test:e2e` | Pruebas de punta a punta: la API completa contra PostgreSQL real. Requiere `docker compose up -d`; usa una base separada (puerto 5433) y nunca toca la de desarrollo |
| `npm run test:cov` | Cobertura de las pruebas unitarias |
| `npm run lint` y `npm run build` | Análisis estático y compilación |

### Endpoints disponibles

| Método y ruta | Auth | Descripción |
| --- | :---: | --- |
| `GET /api/v1/capabilities` | Pública | Anuncia la variante: `find-and-guide` |
| `POST /api/v1/auth/register` | Pública | Registro; devuelve el token de acceso |
| `POST /api/v1/auth/login` | Pública | Inicio de sesión |
| `GET /api/v1/auth/me` | Bearer | Perfil del usuario |
| `GET /api/v1/pets` | Bearer | Listado paginado de mascotas (`?page=1&limit=20`) |
| `POST /api/v1/pets` | Bearer | Alta de mascota |
| `GET /api/v1/pets/{petId}` | Bearer | Detalle |
| `PATCH /api/v1/pets/{petId}` | Bearer | Edición parcial |
| `DELETE /api/v1/pets/{petId}` | Bearer | Baja (desvincula collar y borra comandos asociados) |
| `POST /api/v1/pairing-codes` | Bearer | Genera código de emparejamiento en Ovenbird (10 min) |
| `GET /api/v1/devices` | Bearer | Listado paginado de collares propios y libres en ventana de 10 min |
| `PUT /api/v1/pets/{petId}/device` | Bearer | Vincula un collar de Ovenbird a una mascota (`409` en conflictos, idempotente) |
| `DELETE /api/v1/pets/{petId}/device` | Bearer | Desvincula el collar de una mascota |
| `POST /api/v1/embed-token` | Bearer | Emite token de corta duración para `@ovenbird/react` (`1..50` dispositivos) |
| `POST /api/v1/pets/{petId}/find-me` | Bearer | *(Variante `find-and-guide`)* Envía comando asíncrono `find_me` (`202 Accepted`) |
| `GET /api/v1/pets/{petId}/commands/{commandId}` | Bearer | *(Variante `find-and-guide`)* Consulta estado de un comando `find_me` |

### Estructura

```text
backend/
├── prisma/            esquema y migraciones
├── src/
│   ├── common/        configuración, errores RFC 9457, paginación y guard JWT
│   ├── database/      conexión a PostgreSQL (PrismaService)
│   ├── ovenbird/      integración @ovenbird/node y traducción de errores
│   ├── auth/          registro, login y perfil
│   ├── pets/          mascotas
│   ├── devices/       códigos de emparejamiento, listado y vínculo de collares
│   ├── embed/         tokens de embebido para el mapa
│   ├── find-me/       variante find-and-guide (comandos find_me y estado)
│   └── capabilities/  anuncio de la variante
└── test/              pruebas de punta a punta
```

Cada módulo de dominio se organiza en tres capas: **controller** (rutas HTTP y validación) → **service** (reglas de negocio) → **repository** (consultas a la base).

### Decisiones de diseño y requisitos no funcionales

- **Modularidad.** Un módulo NestJS por dominio y tres capas por módulo, cada una con una sola responsabilidad.
- **Independencia.** El acceso a la base está aislado en los repositorios (únicas clases que conocen Prisma) y la comunicación con Ovenbird IoT Cloud está centralizada en `src/ovenbird/` vía `@ovenbird/node`. Los servicios se prueban con repositorios y SDK simulados.
- **Acceso.** Autenticación con JWT firmado. El usuario sale siempre del token, nunca del cuerpo ni de la URL. Las consultas de mascotas, dispositivos, tokens de embebido y comandos validan estrictamente la pertenencia al usuario; un `petId` ajeno responde `404 PET_NOT_FOUND` para no revelar existencia, y en `GET /devices` los collares libres se filtran por la ventana de 10 minutos de los códigos generados por ese usuario.
- **Protección de la información.** Las contraseñas se guardan con bcrypt (hash con sal por usuario) y nunca se devuelven ni se registran. El login responde lo mismo ante un email inexistente y ante una contraseña incorrecta. Las credenciales de Ovenbird permanecen únicamente en el servidor; el frontend solo recibe tokens de embebido de alcance acotado.
- **Entradas no confiables.** Todos los cuerpos y parámetros se validan con DTO. Los campos desconocidos se descartan sin rechazar el pedido, para aceptar frontends de otros grupos.
- **Secretos.** Solo en variables de entorno validadas al arrancar. `.env` está fuera del repositorio y nunca se registran secretos ni detalles internos de autenticación de Ovenbird.
- **Integridad.** La unicidad del email y del dispositivo vinculado la garantiza la base de datos, no solo el código: dos pedidos simultáneos no pueden duplicarlos.
- **Manejo de errores.** Todas las respuestas de error usan RFC 9457 (`application/problem+json`) con un `code` estable. Los errores de `@ovenbird/node` se traducen (`404`, `422`, `429`, y `502`/`503` genérico para fallas de autenticación, red o `5xx` de la plataforma) sin filtrar detalles internos.
- **Recuperación.** Si la base de datos o Ovenbird no están disponibles temporalmente, el SDK reintenta fallas transitorias y las rutas responden `503` de forma controlada; el servicio se recupera automáticamente cuando vuelve la disponibilidad.
- **Configurabilidad.** Puerto, base de datos, parámetros de JWT, credenciales de Ovenbird y `FIND_ME_TTL_S` se cambian por variables de entorno, sin tocar el código.
- **Verificabilidad.** Pruebas unitarias con Jest de todos los servicios y del traductor de errores, pruebas de punta a punta contra PostgreSQL real (incluyendo aislamiento entre usuarios y verificación del esquema OpenAPI), y validación contra el dispositivo virtual de Ovenbird.
- **Interoperabilidad.** Prefijo `/api/v1`, CORS habilitado, modelos y códigos HTTP del contrato común, `GET /capabilities` y etiqueta OpenAPI `x-variant: "find-and-guide"` para que un frontend ajeno oculte lo que no conoce.
- **Pruebas con Jest.** Es lo que pide la consigna. Como el proyecto es ESM (así lo genera NestJS 12), los scripts corren Jest con la opción `--experimental-vm-modules` de Node.




# Firmware — Dispositivo 1 (Collar: Arduino Nano + LoRa + GPS)

Obtiene su posición, la transmite periódicamente a la unidad por LoRa y atiende sus comandos: hacer sonar el aviso, cambiar el intervalo de reporte y enviar una telemetría a pedido. Solo habla con la unidad: no tiene Bluetooth ni WiFi y no lleva credenciales.

**Diseño:** la lógica está separada del hardware, para poder probarla en la PC y simular lo que no hay.
- `lib/`: lógica pura, sin hardware (se prueba en la PC).
- `src/`: la capa fina que toca la placa.

## Módulos

**lib/ (lógica)**
- `crc16`, `bytes`, `frame_codec`, `frame_stream`: el protocolo LoRa (CRC, armado y validación de tramas, lectura desde un flujo de bytes). Es una copia del de la unidad, para que los dos armen y validen las tramas igual.
- `radio`: interfaz `IRadio`, con tres versiones (consola, RadioSim y módulo real), para aislar el hardware.
- `collar`: une todo el flujo en una sola llamada (`tick`): recibe comandos, envía el ACK y la telemetría periódica, y recupera la radio si falla.
- `command_handler`: ejecuta los comandos de la unidad, valida sus rangos, arma el ACK y no repite una retransmisión.
- `find_me`: el aviso. Decide cuánto dura, cuándo se apaga solo y el patrón intermitente.
- `nmea_route`: GPS simulado. Genera sentencias NMEA recorriendo una ruta pregrabada.
- `battery`: convierte la lectura analógica en porcentaje (apagado por defecto).
- `collar_console`: consola por el monitor serie que simula la unidad.

**src/ (hardware)**
- `main.cpp`: une los puertos con la lógica. Modo consola, RadioSim o placa real.
- `hw.cpp`: buzzer, LED, llave "GPS sin señal", batería y watchdog.
- `gps.cpp`: pasa el NMEA (simulado o del NEO-6M) por TinyGPS++, la misma librería en los dos casos.
- `radio_console.cpp`, `radio_serial.cpp`, `radio_sx1278.cpp`: las tres radios. Consola de texto, RadioSim (tramas crudas por el puerto serie) y módulo LoRa real (librería LoRa).
- `console_io.cpp`, `diag.cpp`: consola y registros del monitor serie.

## Decisiones según requisitos no funcionales

- **Recuperación:** watchdog de 8 s, el máximo que permite el ATmega328P (la unidad usa 10 s en el ESP32). Si la radio falla se reinicia solo el módulo de radio, cada 5 s, hasta que vuelva a responder. No se reinicia el collar, porque el Nano no tiene estado que un reinicio deba limpiar (sin memoria dinámica ni pilas de red). Tras un reinicio por watchdog el collar vuelve a transmitir solo y lo avisa con la bandera `REINICIO` en sus 3 primeras tramas, así la unidad lo vuelve a ONLINE sin intervención.
- **Estado seguro:** el aviso es finito: se apaga solo al vencer, tiene un tope de 60 s aunque el valor llegue mal, arranca apagado y un reinicio lo deja apagado. El intervalo configurado no se guarda: tras un reinicio vuelve a 10 s, igual que la unidad, que al ver `REINICIO` olvida el intervalo anterior.
- **Estabilidad:** sin `malloc` ni `String`, buffers fijos, tiempos tolerantes al desborde del reloj (~49 días), lecturas de radio acotadas por vuelta. RAM medida: 53,6 % (consola) y 43,3 % (real).
- **Integridad y trazabilidad:** cada trama recibida pasa los 7 controles de la especificación antes de ejecutarse, y al enviar se aplica la misma regla estricta que usa la unidad al recibir. Cada telemetría lleva su `SEQ`, que solo avanza si la trama salió. Cada ACK repite el `CMD_ID` y el código del comando que confirma.
- **Tolerancia a fallas de enlace:** la telemetría no espera respuesta: una trama perdida se reemplaza por la siguiente. Sin señal de GPS se informa "sin fix" con la antigüedad de la última posición (`FIX_AGE`), nunca una posición vieja como actual. Un comando retransmitido por la unidad (mismo `CMD_ID`) recibe el mismo ACK sin ejecutarse otra vez.
- **Entradas no confiables:** todo lo que llega por radio se valida (encabezado, largo, CRC, `DEV_ID`, rangos). Una trama inválida o para otro collar se descarta sin respuesta; un parámetro fuera de rango o un comando desconocido se contesta con un ACK de error. La consola también valida lo que se escribe.
- **Secretos e identidad:** el collar no habla con la nube ni maneja credenciales. Su identidad es el `DEV_ID` (`0x0401`: grupo 4, collar 1) y solo atiende comandos dirigidos a él. Los registros no muestran coordenadas.
- **Modularidad e independencia:** un módulo por responsabilidad. La lógica no incluye `Arduino.h`: recibe el tiempo, la posición y la batería como datos. La radio es la única pieza detrás de una interfaz, porque es la única con varias versiones.
- **Configurabilidad:** todo en `include/config.h` (identidad, intervalo, tipo de radio, pines, watchdog). Los valores locales van en `config_local.h`, fuera del repositorio.
- **Verificabilidad y diagnóstico:** 103 pruebas automáticas (vectores oficiales de LoRa, errores, entradas al azar), incluida una de end to end contra el código real de la unidad. El comando `status` muestra estado y contadores, y la consola indica por qué descarta una trama.
- **Interoperabilidad:** parámetros LoRa y trama tal cual acordados, sin TLV ni comandos propios. Un comando de otra variante se contesta `NO_SOPORTADO`. Para usarlo con la unidad de otro grupo solo se cambia el `DEV_ID`.
- **Eficiencia:** una trama de 23 a 28 bytes cada 10 s (cerca del 0,6 % del canal), con intervalo configurable de 5 a 3600 s. El período varía ±10 % al azar para no chocar siempre con otro collar. No hay retransmisiones propias y el aviso es intermitente.

## Decisiones del grupo "Buscar y guiar"

- **Aviso para ubicar a la mascota:** buzzer y LED juntos, intermitentes (200 ms cada 400 ms), durante los segundos pedidos (0 a 60). `0` lo apaga y una orden nueva reemplaza el tiempo.
- **Confirmación real:** el collar contesta `ACK OK` recién después de validar la orden y activar el aviso; si no puede cumplirla contesta el motivo. Es el ACK que la unidad espera para informar "ok".
- **Respuesta inmediata:** el collar escucha siempre (`ESCUCHA_CONTINUA`), así la unidad envía la orden en el acto. El ACK sale antes que cualquier telemetría y, en placa, 50 ms después de recibir la orden, para que la unidad alcance a volver a escuchar.
- **Reintentos sin efecto doble:** si el ACK se pierde, el reintento de la unidad recibe el mismo ACK y el aviso no vuelve a empezar.

## Cómo usarlo

**1. Tests en la PC (requiere `g++`)**
`powershell -ExecutionPolicy Bypass -File .\test.ps1` (o `make test`).

**2. Simulación en Wokwi**
Proyecto: https://wokwi.com/projects/482058035064523777. El circuito tiene el buzzer, el LED y una llave "GPS sin señal". Comandos de la consola serie, que hace de unidad:
- `find 10` / `find 0`: hace sonar el aviso 10 segundos / lo apaga.
- `interval 30`: cambia el intervalo de reporte.
- `req`: pide una telemetría con la versión de firmware.
- Una trama en hexadecimal, sola, sin nada adelante: el collar la recibe como si llegara por radio. Ejemplo (vector oficial `FIND_ME 10`): `AA 55 01 02 0D 04 01 02 02 01 0A 2B 7E`.
- `status`: contadores y estado.

Cada trama ocupa dos líneas: quién la envía y qué lleva, y debajo los bytes solos, para copiarlos enteros:

```text
unidad -> collar: comando id=2 codigo=2 params=0A
AA 55 01 02 0D 04 01 02 02 01 0A 2B 7E
collar -> unidad: ack id=2 codigo=2 resultado=OK
AA 55 01 03 0C 04 01 02 02 00 52 3C
```

**3. PlatformIO (compilar para la placa)**
`pio run -e nano_sim` (consola, el de Wokwi), `-e nano_link` (RadioSim: tramas crudas por el puerto serie) y `-e nano_real` (radio y GPS reales).


**4. Probar con la unidad (propia o de otro grupo)**
Para otro grupo, poner su número en `COLLAR_GROUP_NUMBER` de `config.h`. La unidad del grupo imprime la trama que envía (`trama (hex): ...`): esos bytes se pegan tal cual en la consola del collar. En el otro sentido, la línea de bytes del collar se pega en la consola de la unidad después de `rx`.

## Limitaciones

- **Hardware real sin validar:** `radio_sx1278.cpp` (LoRa) y la lectura del NEO-6M solo se verificó que compilan. No hubo placa.
- **Wokwi no simula LoRa:** la consola sustituye a la radio. No se midieron alcance, colisiones ni consumo.
- **Unidad simulada a mano:** en Wokwi la unidad se simula con la consola. No se pudo unir en un mismo proyecto con la unidad del dispositivo 2; la interacción entre ambos se verifica con la prueba end to end en la PC.
- **Batería sin medir:** se informa como desconocida, que la especificación permite.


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
- **Interoperabilidad:** parámetros LoRa y trama tal cual acordados. Los TLV desconocidos se ignoran. 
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

**6. Smoke real del puente contra Ovenbird Cloud**
`npm run test:real-cloud` (requiere `libcurl` y las credenciales `OVENBIRD_*` en `backend/.env`). El propio script obtiene un `bridgeToken` descartable con `/v1/auth/token` → `/v1/pairing/codes` → `/v1/app/pair`, corre `cloud_bridge_smoke` y `telemetry_uplink` con el adaptador `IHttp` nativo, compara la historia de la nube con la evidencia y borra el dispositivo al terminar. El token vive solo en el entorno del proceso, no se imprime ni se guarda. Termina con `REAL CLOUD SMOKE OK`.

## Limitaciones

- **Hardware real sin validar:** `radio_sx1278.cpp` (LoRa) y `ble_nimble.cpp` (BLE) solo se verificó que compilan. No hubo placa, y la consigna indica que el BLE se prueba en placa real.
- **Wokwi no simula Bluetooth:** el puente a Ovenbird sustituye a la app. Es solo simulación y el firmware real no lo lleva.
- **Collar simulado a mano:** en Wokwi el collar se simula con la consola (`tel`, `ack`). No se pudo unir en un mismo proyecto con el collar del dispositivo 1.
- **Smoke real parcial:** contra la nube real solo se verifican ingest y polling de comandos. No se inyectan comandos `find_me` reales (sus IDs los genera la plataforma): el ACK y los escenarios de falla siguen cubiertos por `FakeCloud`. Tampoco se prueba la app cerrada de Ovenbird Smart, ni LoRa RF, ni el pegamento WiFi/TLS de ESP32.
