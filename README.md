# IoT — Seguimiento de mascotas (Grupo 4)

## Backend (NestJS)

API REST del grupo bajo `/api/v1`, según el contrato común de [`docs/ESPECIFICACION_INTEROPERABILIDAD_COMPLETA.md`](docs/ESPECIFICACION_INTEROPERABILIDAD_COMPLETA.md) y la extensión de la variante en [`docs/EXTENSION_GRUPO_4.md`](docs/EXTENSION_GRUPO_4.md).

> Esta sección cubre la base del servidor, la base de datos, la autenticación y las mascotas. La integración con Ovenbird (dispositivos, mapa y `find-me`) se documenta acá cuando esté integrada.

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
| `OVENBIRD_URL`, `OVENBIRD_CLIENT_ID`, `OVENBIRD_CLIENT_SECRET`, `FIND_ME_TTL_S` | Integración con Ovenbird IoT Cloud | ver `.env.example` |

`PORT`, `DATABASE_URL`, `JWT_SECRET` y `JWT_EXPIRES_IN` se validan al arrancar: si falta alguna o tiene un valor inválido, el servidor no inicia y el mensaje indica cuál.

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
| `DELETE /api/v1/pets/{petId}` | Bearer | Baja |

### Estructura

```text
backend/
├── prisma/            esquema y migraciones
├── src/
│   ├── common/        configuración, errores RFC 9457, paginación y guard JWT
│   ├── database/      conexión a PostgreSQL (PrismaService)
│   ├── auth/          registro, login y perfil
│   ├── pets/          mascotas
│   └── capabilities/  anuncio de la variante
└── test/              pruebas de punta a punta
```

Cada módulo de dominio se organiza en tres capas: **controller** (rutas HTTP y validación) → **service** (reglas de negocio) → **repository** (consultas a la base).

### Decisiones de diseño y requisitos no funcionales

- **Modularidad.** Un módulo NestJS por dominio y tres capas por módulo, cada una con una sola responsabilidad.
- **Independencia.** El acceso a la base está aislado en los repositorios: son las únicas clases que conocen Prisma. Los servicios se prueban con el repositorio simulado, y la herramienta de base de datos puede reemplazarse sin tocar las reglas de negocio.
- **Acceso.** Autenticación con JWT firmado. El usuario sale siempre del token, nunca del cuerpo ni de la URL. Las consultas de mascotas llevan el dueño en el filtro, y un recurso ajeno responde `404 PET_NOT_FOUND` igual que uno inexistente, para no revelar que existe.
- **Protección de la información.** Las contraseñas se guardan con bcrypt (hash con sal por usuario) y nunca se devuelven ni se registran. El login responde lo mismo ante un email inexistente y ante una contraseña incorrecta.
- **Entradas no confiables.** Todos los cuerpos y parámetros se validan con DTO. Los campos desconocidos se descartan sin rechazar el pedido, para aceptar frontends de otros grupos.
- **Secretos.** Solo en variables de entorno validadas al arrancar. `.env` está fuera del repositorio.
- **Integridad.** La unicidad del email y del dispositivo vinculado la garantiza la base de datos, no solo el código: dos pedidos simultáneos no pueden duplicarlos.
- **Manejo de errores.** Todas las respuestas de error usan RFC 9457 (`application/problem+json`) con un `code` estable. Un error inesperado devuelve un mensaje genérico y el detalle queda solo en el registro del servidor.
- **Recuperación.** Si la base de datos no está disponible, las rutas que la usan responden un error genérico, el resto sigue funcionando y el servicio se recupera solo cuando la base vuelve.
- **Configurabilidad.** Puerto, base de datos y parámetros de los tokens se cambian por variables de entorno, sin tocar el código.
- **Verificabilidad.** Pruebas unitarias de los servicios y pruebas de punta a punta contra PostgreSQL real, incluidas las de aislamiento entre usuarios.
- **Interoperabilidad.** Prefijo `/api/v1`, CORS habilitado, modelos y códigos HTTP del contrato común, y `GET /capabilities` para que un frontend ajeno oculte lo que no conoce.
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
