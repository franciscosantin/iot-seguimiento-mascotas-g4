# IoT — Seguimiento de mascotas (Grupo 4)

Sistema IoT completo de seguimiento de mascotas integrado con **Ovenbird IoT Cloud**, compuesto por dos microcontroladores (collar y unidad del usuario), un backend en NestJS y un portal web en Next.js.

## Variante asignada: Buscar y guiar (`find-and-guide`)

Además de las funciones obligatorias del producto (telemetría GPS por LoRa, perfil BLE v1, CRUD de mascotas, emparejamiento y mapa embebido), el Grupo 4 implementa **Buscar y guiar**:

- **Hacer sonar el collar bajo demanda:** el usuario dispara `find_me` (0 a 60 s; `0` detiene) desde el frontend o la app, y recibe confirmación solo cuando el collar ejecutó realmente la orden (`ACK OK`), nunca de forma optimista.
- **Estado y frescura visibles:** la unidad muestra si el collar está `ONLINE`, `OFFLINE` o `SIN DATOS`, la antigüedad de la última posición (`RECIENTE` / `VIEJA` / `MUY VIEJA`) y el resultado del comando (`ENVIANDO` / `CONFIRMADA` / `SIN RESPUESTA`), acompañado de LED y buzzer.
- **Compatibilidad:** la variante no modifica la trama LoRa ni el perfil BLE v1; en la API REST agrega únicamente `POST /api/v1/pets/{petId}/find-me` y `GET /api/v1/pets/{petId}/commands/{commandId}`, anunciados mediante `GET /api/v1/capabilities` (`variants: ["find-and-guide"]`).

Contratos de referencia: [`docs/ESPECIFICACION_INTEROPERABILIDAD_COMPLETA.md`](docs/ESPECIFICACION_INTEROPERABILIDAD_COMPLETA.md) y [`docs/EXTENSION_GRUPO_4.md`](docs/EXTENSION_GRUPO_4.md).

---

## Arquitectura

```mermaid
flowchart LR
    Collar["Dispositivo 1: Collar\n(Arduino Nano + GPS + LoRa)"]
    Unidad["Dispositivo 2: Unidad\n(ESP32 + LoRa + BLE + OLED)"]
    App["App Ovenbird Smart\n(Cátedra)"]
    Cloud["Ovenbird IoT Cloud\n(Cátedra)"]
    Backend["Backend NestJS\n(/api/v1 + @ovenbird/node)"]
    DB[("PostgreSQL 17")]
    Frontend["Frontend Next.js\n(BFF + @ovenbird/react)"]

    Collar <-->|"LoRa 433 MHz / RadioSim"| Unidad
    Unidad <-->|"BLE v1 (ob.lora.unit)"| App
    App <-->|"HTTPS"| Cloud
    Unidad -.->|"Puente simulado Wokwi\n(solo CLOUD_SIM=1)"| Cloud
    Backend <-->|"@ovenbird/node"| Cloud
    Backend <-->|"Prisma"| DB
    Frontend <-->|"REST /api/v1 (BFF)"| Backend
    Frontend <-->|"@ovenbird/react\n(embedToken)"| Cloud
```

### Estructura del repositorio

| Carpeta | Contenido |
| --- | --- |
| `backend/` | API REST en NestJS 12, Prisma + PostgreSQL 17, Swagger y tests Jest (unitarios y E2E). |
| `frontend/` | Portal web en Next.js 16 + React 19, BFF `/api/v1`, mapa con `@ovenbird/react` y tests nativos de Node. |
| `firmware/dispositivo1/` | Firmware del collar (Arduino Nano + LoRa SX1278 + GPS NEO-6M) y simulación Wokwi. |
| `firmware/dispositivo2/` | Firmware de la unidad (ESP32 + LoRa SX1278 + BLE NimBLE + OLED) y simulación Wokwi. |
| `firmware/native-e2e/` | Simulación nativa C++ collar + unidad contra nube falsa o real (`libcurl`). |
| `e2e/` | Pruebas E2E integrales con Playwright (Frontend + Backend + PostgreSQL + firmware nativo). |
| `docs/` | Consigna, contratos de interoperabilidad, extensión del Grupo 4 y OpenAPI. |

---

## Requisitos previos

- **Node.js 22.12+** (Backend, Frontend y pruebas E2E).
- **Docker** (PostgreSQL 17 para desarrollo y tests del Backend).
- **Opcionales (Firmware):** `g++` y `make` (o PowerShell) para tests nativos en PC; **PlatformIO** (`pio`) para compilar a placa; `libcurl` para el smoke test contra Ovenbird Cloud real.

---

## Cómo levantar cada componente en local

> **Orden recomendado:** 1) PostgreSQL + Backend (`:3001`) → 2) Frontend (`:3000`) → 3) Simulación de firmware en Wokwi o tests nativos.

### 1. Backend (NestJS)

```bash
cd backend
npm install             # instala dependencias y genera el cliente Prisma
cp .env.example .env    # completar credenciales de Ovenbird y JWT_SECRET
docker compose up -d    # PostgreSQL dev (5432) y tests (5433)
npm run db:deploy       # aplica migraciones
npm run start:dev       # levanta en http://localhost:3001
```

- API: `http://localhost:3001/api/v1`
- Swagger: `http://localhost:3001/api/docs` (OpenAPI JSON en `/api/docs-json`)

#### Variables de entorno (`backend/.env`)

Basadas en `backend/.env.example`. Se validan al arrancar (`src/common/config/env.validation.ts`).

| Variable | Descripción | Ejemplo |
| --- | --- | --- |
| `PORT` | Puerto HTTP del servidor | `3001` |
| `DATABASE_URL` | Cadena de conexión a PostgreSQL | `postgresql://pets:pets@localhost:5432/pets` |
| `JWT_SECRET` | Clave para firmar JWT (mínimo 32 caracteres) | — |
| `JWT_EXPIRES_IN` | Vigencia del token en segundos | `3600` |
| `OVENBIRD_URL` | Endpoint de Ovenbird IoT Cloud (solo servidor) | `https://iotplatform.ovenbirdconsulting.com.ar` |
| `OVENBIRD_CLIENT_ID` | ID de cliente del proyecto en Ovenbird (solo servidor) | — |
| `OVENBIRD_CLIENT_SECRET` | Secreto del proyecto en Ovenbird (solo servidor) | — |
| `FIND_ME_TTL_S` | Vigencia del comando `find_me` en segundos (`1..3600`) | `330` |

> **Nota `allowedOrigins`:** registrar en Ovenbird Cloud los orígenes del frontend (`http://localhost:3000`, `http://localhost:3001` y URLs de despliegue) para que `@ovenbird/react` funcione en pruebas locales y cruzadas.

### 2. Frontend (Next.js)

```bash
cd frontend
npm install --legacy-peer-deps --allow-remote=all
cp .env.example .env
npm run dev             # levanta en http://localhost:3000 (modo http contra el Backend)
```

Para ejecutarlo **sin backend** usando repositorios en memoria:

```bash
npm run dev:fake
```

> **Compatibilidad `@ovenbird/react`:** el SDK declara `react ^18` como peer dependency y se transpila vía `transpilePackages` en `next.config.ts`. El proyecto usa Next.js 16 + React 19.3 (probado contra dispositivo virtual y build de producción), por eso la instalación requiere `--legacy-peer-deps --allow-remote=all`.

#### Variables de entorno (`frontend/.env`)

Basadas en `frontend/.env.example`. Nunca contiene secretos de Ovenbird.

| Variable | Descripción | Ejemplo |
| --- | --- | --- |
| `NEXT_PUBLIC_API_URL` | URL base del backend con `/api/v1` (consumida por el BFF) | `http://localhost:3001/api/v1` |
| `NEXT_PUBLIC_OVENBIRD_URL` | Endpoint público de Ovenbird IoT Cloud para `@ovenbird/react` | `https://iotplatform.ovenbirdconsulting.com.ar` |
| `NEXT_PUBLIC_DATA_MODE` | `http` (BFF real) o `fake` (adaptadores en memoria) | `http` |

### 3. Firmware — Dispositivo 1 (Collar: Arduino Nano + LoRa + GPS)

- **Simulación en Wokwi:** https://wokwi.com/projects/482058035064523777  
  Incluye buzzer, LED y llave de "GPS sin señal". Comandos del monitor serie (simula la unidad):
  - `find 10` / `find 0`: activa el aviso 10 s / lo apaga.
  - `interval 30`: cambia el intervalo de reporte (5–3600 s).
  - `req`: solicita telemetría con versión de firmware.
  - `status`: muestra estado y contadores.
  - `<bytes hex>`: inyecta una trama LoRa cruda (ej. vector `FIND_ME 10`: `AA 55 01 02 0D 04 01 02 02 01 0A 2B 7E`).
- **Compilar con PlatformIO** (desde `firmware/dispositivo1/`):
  - `pio run -e nano_sim` (consola / Wokwi)
  - `pio run -e nano_link` (`RadioSim` por puerto serie)
  - `pio run -e nano_real` (SX1278 + NEO-6M reales)
- **Interoperar con otra unidad:** cambiar `COLLAR_GROUP_NUMBER` en `firmware/dispositivo1/include/config.h` (o `config_local.h`, fuera de git). Pegar en la consola los bytes hex que emite la unidad y viceversa.

### 4. Firmware — Dispositivo 2 (Unidad: ESP32 + LoRa + BLE)

- **Simulación en Wokwi:** https://wokwi.com/projects/481884236508053505  
  Comandos del monitor serie:
  - `connect`: simula conexión de la app.
  - `tel 1 2 85`: inyecta telemetría del collar (requerido antes de enviar comandos).
  - `find 10` / `interval 30`: envía órdenes desde la app simulada al collar.
  - `ack N C 0`: simula el ACK del collar.
  - `rx <bytes>` / `status`: inyecta trama cruda / muestra contadores y estado.
- **Compilar con PlatformIO** (desde `firmware/dispositivo2/`):
  - `pio run -e esp32dev` (simulado), `pio run -e esp32real` (LoRa + BLE reales), `pio run -e esp32cloud` (simulación con puente HTTPS a Ovenbird).
- **Conectar Wokwi con Ovenbird Cloud (solo simulación):** activar `CLOUD_SIM 1` en `include/config.h`, obtener un `bridgeToken` emparejando un `ob.lora.unit` vía Swagger de Ovenbird (`/v1/pairing/codes` → `/v1/app/pair`) y cargarlo en RAM por consola con `cloud token <bridgeToken>` (`cloud status` / `cloud off`).
- **Interoperar con otro collar:** ajustar `DEV_ID` en `include/config.h`. `tools/make_frame.py` permite generar tramas de prueba sin Wokwi.

---

## Pruebas y verificación

| Alcance | Directorio | Comando | Qué verifica |
| --- | --- | --- | --- |
| Backend unitarias / cobertura / lint | `backend/` | `npm test` / `npm run test:cov` / `npm run lint` | Servicios, traductor de errores Ovenbird y análisis estático |
| Backend E2E | `backend/` | `npm run test:e2e` | API completa contra PostgreSQL real (`:5433`), aislamiento y OpenAPI |
| Frontend unitarias / lint | `frontend/` | `npm test` / `npm run lint` | Flujos críticos, mappers DTO, BFF y fronteras de arquitectura |
| Collar (D1) nativas | `firmware/dispositivo1/` | `make test` (o `.\test.ps1`) | 103 pruebas: vectores LoRa, errores, fuzzing y E2E contra D2 |
| Unidad (D2) nativas | `firmware/dispositivo2/` | `make test` (o `.\test.ps1`) | ~300 pruebas: vectores LoRa/BLE, reintentos, fuzzing y supervisor |
| Sistema completo E2E | raíz (`/`) | `npm run test:e2e` | Playwright + Frontend + Backend + PostgreSQL (`:5433`) + firmware nativo |
| Smoke nube real | raíz (`/`) | `npm run test:real-cloud` | Ingest y polling real del firmware contra Ovenbird Cloud (usa `backend/.env` y borra el dispositivo al terminar) |

---

## Decisiones de diseño por componente

### Backend (`backend/`)
- **Tres capas por dominio:** `controller` (HTTP y validación DTO) → `service` (reglas de negocio) → `repository` (Prisma). Módulos: `auth`, `pets`, `devices`, `embed`, `find-me`, `capabilities`, `ovenbird`, `database`, `common`.
- **Base de datos:** PostgreSQL 17 con tablas `users`, `pets`, `pairing_codes` y `find_me_commands` (`backend/prisma/schema.prisma`).
- **Endpoints (`/api/v1`):**
  - Públicos: `GET /capabilities`, `POST /auth/register`, `POST /auth/login`.
  - Protegidos (Bearer JWT): `GET /auth/me`, CRUD `pets` (`GET/POST /pets`, `GET/PATCH/DELETE /pets/{petId}`), `POST /pairing-codes`, `GET /devices`, `PUT/DELETE /pets/{petId}/device`, `POST /embed-token`, y variante `find-and-guide` (`POST /pets/{petId}/find-me` → `202`, `GET /pets/{petId}/commands/{commandId}`).

### Frontend (`frontend/`)
- **Arquitectura en capas** (`Presentation → Business Logic ← Data Logic`) verificada automáticamente por `test/layer-boundaries.test.mts`:
  - `lib/domain/`: entidades, reglas, puertos (`PetRepository`, etc.) y casos de uso sin imports de Next.js, React ni Ovenbird.
  - `lib/infrastructure/`: cliente HTTP, mappers DTO, adaptadores HTTP y `fake`, helpers del BFF y composition root (`container.ts`).
  - `lib/presentation/`: hooks, validación Formik + Zod, copys de error y adaptadores del mapa (`@ovenbird/react`).
- **BFF (`app/api/v1/[...path]/route.ts`):** el navegador siempre llama al mismo origen `/api/v1/*`, evitando problemas de CORS y desacoplando la URL del backend.

### Firmware (`firmware/dispositivo1/` y `firmware/dispositivo2/`)
- **Separación lógica / hardware:** `lib/` contiene lógica C++ pura (sin `Arduino.h`, testeable en PC); `src/` contiene la capa fina de hardware (pines, RadioLib/LoRa, NimBLE, TinyGPS++, OLED, watchdog).
- **Decisiones de `find-and-guide`:**
  - El collar escucha de forma continua (`ESCUCHA_CONTINUA = 1`), activa buzzer + LED intermitentes (200 ms cada 400 ms, tope 60 s) y emite `ACK OK` recién al confirmar la activación.
  - La unidad mantiene cola y reintentos acotados (hasta 3) y nunca responde `ok` sin recibir el `ACK` real del collar; tras agotar reintentos informa `sin respuesta`.
- **Limitaciones conocidas:** los drivers de hardware físico (`radio_sx1278.cpp`, `ble_nimble.cpp`, lectura real NEO-6M) fueron verificados por compilación pero no en placa física; Wokwi no simula BLE ni enlace RF LoRa entre ambos proyectos (la interacción D1↔D2 se verifica en pruebas nativas C++ en PC); en el collar la batería se reporta como desconocida según lo permite la especificación.

---

## Justificación de los requisitos no funcionales

### 1. Robustez y disponibilidad
- **Recuperación:** el collar usa watchdog de 8 s (máximo del ATmega328P), reinicia solo la radio cada 5 s si falla y avisa reinicios con el flag `REINICIO` en sus 3 primeras tramas. La unidad usa watchdog de 10 s, reinicia el módulo LoRa antes de reiniciar la placa (3 fallos), vuelve al collar a `ONLINE` automáticamente y aplica backoff exponencial (2 a 60 s) en el puente simulado. En backend, `@ovenbird/node` reintenta fallas transitorias y las rutas devuelven `503` controlado ante caídas temporales de PostgreSQL o Ovenbird. El frontend muestra estados de carga/error y permite reintentar sin perder contexto.
- **Estado seguro:** el aviso del collar arranca apagado, tiene tope rígido de 60 s y se apaga al vencer o tras un reinicio (el intervalo vuelve a 10 s). La unidad limita sonidos de buzzer a 1,5 s, evita comandos pendientes eternos, entra en modo degradado tras 3 reinicios consecutivos y apaga el puente si la nube rechaza el token.
- **Estabilidad:** ambos firmwares evitan memoria dinámica (`malloc`/`String`), usan buffers fijos y aritmética tolerante al desborde de `millis()` (~49 días). RAM medida: 43,3 %–53,6 % en Nano y 7,4 %–11,8 % en ESP32.

### 2. Confiabilidad de los datos
- **Integridad:** todas las tramas LoRa pasan los 7 controles de la especificación (encabezado, versión, tipo, largo, CRC-16, `DEV_ID` y rangos) antes de procesarse; las inválidas se descartan. En backend, la unicidad de `email` y de dispositivo vinculado se garantiza mediante constraints en PostgreSQL (no solo en memoria). En frontend, los mappers de infraestructura normalizan y validan los DTOs recibidos.
- **Trazabilidad:** cada telemetría lleva número de secuencia (`SEQ`) y cada comando/ACK se correlaciona por `CMD_ID` (y `ble_cmd_id` ↔ `lora_cmd_id` en la unidad). La unidad contabiliza tramas aceptadas, duplicadas, inválidas, perdidas y desordenadas.
- **Tolerancia a fallas de enlace:** la telemetría es fire-and-forget; sin fix GPS se informa "sin fix" junto a `FIX_AGE` sin reutilizar coordenadas viejas como actuales. Los reintentos con igual `CMD_ID` devuelven el mismo ACK sin re-ejecutar el aviso. La unidad marca `OFFLINE` tras `T_offline` y expone la antigüedad de la posición en pantalla y por BLE (`STATUS.age_s`), visible también en el frontend con `useDeviceStatus`.

### 3. Seguridad
- **Secretos:** `OVENBIRD_CLIENT_ID`, `OVENBIRD_CLIENT_SECRET` y `JWT_SECRET` viven únicamente en `backend/.env` (fuera de git), validados al iniciar y nunca logueados ni expuestos al frontend. El frontend solo recibe tokens de embebido de corta duración vía `POST /api/v1/embed-token`. En Wokwi (público), el `bridgeToken` de simulación se carga por consola solo en RAM y nunca figura en el código.
- **Entradas no confiables:** validación estricta en todos los bordes — tramas LoRa/BLE/consola en firmware, DTOs con `class-validator` en backend (descartando campos desconocidos para interoperabilidad), y formularios con Formik + Zod en frontend.
- **Acceso:** autenticación JWT verificada en el servidor; la identidad del usuario proviene siempre del token. Todos los endpoints filtran estrictamente por propietario (`petId` ajeno responde `404 PET_NOT_FOUND` para no filtrar existencia) y `GET /devices` limita collares libres a la ventana de 10 minutos de los códigos del propio usuario.
- **Identidad de los dispositivos:** cada collar posee su `DEV_ID` único (`0x0401`: grupo 4, collar 1) y descarta comandos para otros IDs; cada unidad se empareja en Ovenbird con su propio `UID` y `bridgeToken` dentro del tenant aislado del grupo.
- **Protección de la información:** contraseñas almacenadas con `bcrypt` (hash + sal por usuario), nunca devueltas ni registradas; el login devuelve el mismo error ante email inexistente o clave inválida; comunicación con Ovenbird Cloud por HTTPS.

### 4. Mantenibilidad y calidad
- **Modularidad:** separación explícita por dominio/responsabilidad en los tres proyectos (módulos NestJS en 3 capas, arquitectura hexagonal en frontend verificada por test, y módulos C++ acotados en `lib/` y `src/`).
- **Independencia:** Prisma aislado en repositorios, Ovenbird aislado en `backend/src/ovenbird/` y adaptadores del frontend, y hardware de firmware detrás de interfaces (`IRadio`, `IBle`, `IHttp`), permitiendo modo `fake` en frontend y ejecución completa en PC para firmware.
- **Configurabilidad:** variables de entorno documentadas en `.env.example` (backend y frontend) y parámetros de firmware centralizados en `include/config.h` con overrides locales en `config_local.h` (ignorado por git).
- **Verificabilidad:** pruebas unitarias automatizadas en todos los proyectos (Jest, Node test runner, >400 tests C++ con vectores oficiales y fuzzing) más verificación punta a punta con `npm run test:e2e` (Playwright + firmware nativo) y `npm run test:real-cloud`.
- **Manejo de errores:** backend estandariza respuestas con **RFC 9457** (`application/problem+json`) y códigos estables, traduciendo errores de `@ovenbird/node` sin exponer detalles internos. El frontend traduce esos códigos a mensajes claros para el usuario.

### 5. Interoperabilidad entre grupos
- **Intercambiabilidad y contratos:** prefijo `/api/v1`, CORS habilitado, modelos HTTP, parámetros LoRa y perfil BLE v1 implementados según el acuerdo común. Cambiar de collar/unidad de otro grupo requiere solo ajustar `COLLAR_GROUP_NUMBER` / `DEV_ID`; cambiar de backend en frontend requiere solo cambiar `NEXT_PUBLIC_API_URL`.
- **Compatibilidad de variantes:** `GET /api/v1/capabilities` y la extensión OpenAPI `x-variant: "find-and-guide"` permiten que frontends ajenos ignoren la variante y que nuestro frontend oculte controles no soportados por otros backends. En firmware, TLVs desconocidos se ignoran y comandos desconocidos responden `NO_SOPORTADO`.
- **Comprobación:** verificada mediante vectores oficiales LoRa/BLE, intercambio de tramas hex en consola y contrato OpenAPI validado en tests E2E.

### 6. Eficiencia, observabilidad y documentación
- **Eficiencia:** trama LoRa compacta (23–28 bytes, ~0,6 % de uso de canal a 10 s) con jitter aleatorio de ±10 % para evitar colisiones periódicas, intervalo configurable (5–3600 s), aviso intermitente, reintentos acotados y redibujado de OLED/BLE solo ante cambios.
- **Diagnóstico:** comando `status` y motivo de reinicio en ambos firmwares (sin loguear coordenadas); en backend errores trazables sin secretos; en frontend `instrumentation.ts` registra errores de servidor con `requestId`, método y ruta omitiendo explícitamente `request.path` y `request.headers` para no exponer credenciales ni query strings.
- **Reproducibilidad:** todos los componentes pueden construirse, configurarse y verificarse localmente siguiendo este README y los archivos `.env.example` del repositorio.
