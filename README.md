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
