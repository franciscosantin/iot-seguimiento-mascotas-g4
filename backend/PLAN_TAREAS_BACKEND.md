# Plan de Tareas — Backend NestJS (2 Desarrolladores)

División de tareas para implementar la **Interfaz 2** ([`ESPECIFICACION_INTEROPERABILIDAD_COMPLETA.md`](./ESPECIFICACION_INTEROPERABILIDAD_COMPLETA.md)) y la **Variante Grupo 4 (`find-and-guide`)** ([`EXTENSION_GRUPO_4.md`](./EXTENSION_GRUPO_4.md)) en `backend/`, equilibrando carga y minimizando el solapamiento de código y lógica.

---

## Resumen de división

| Rol | Foco | Carpetas exclusivas | Endpoints |
| --- | --- | --- | :---: |
| **Dev A** | Infraestructura base, BD, Auth y Mascotas | `src/common/`, `src/database/`, `src/auth/`, `src/pets/`, `src/capabilities/` | **9** (3 Auth + 5 Pets + 1 Capabilities) |
| **Dev B** | Integración `@ovenbird/node`, Dispositivos, Embed y Variante G4 | `src/ovenbird/`, `src/devices/`, `src/embed/`, `src/find-me/` | **7** (4 Devices/Pairing + 1 Embed + 2 Find-Me) |

> **Por qué funciona:** solo **Dev B** toca `@ovenbird/node` y la lógica IoT; solo **Dev A** toca JWT, contraseñas y el CRUD/persistencia de mascotas. Ambos trabajan en carpetas separadas y se acoplan únicamente por contratos pequeños acordados en Fase 0.

---

## Avisos de Dev A (rama `devA-backend`)

**Fase 1 lista — base del servidor**
- Se quitó `@nestjs/observe` y el "Hello World".
- Errores: `throw new AppProblemException(status, 'CODIGO', 'detalle')` → `src/common/errors/app-problem.exception.ts`.
- Paginación: `PaginationQueryDto` y `paginated(data, query, total)` → `src/common/pagination/`.
- Variables: copiar `.env.example` a `.env`. Las `OVENBIRD_*` y `FIND_ME_TTL_S` todavía no se validan: agregalas en `src/common/config/env.validation.ts`.
- Tests e2e: usar `createTestApp()` de `test/helpers/create-test-app.ts` (misma configuración que `main.ts`).

**Fase 2 lista — base de datos**
- ORM: **Prisma 7.10.1**. Instalar siempre con versión (`prisma@7`): `latest` hoy trae la 8 en prueba.
- Levantar: `docker compose up -d` y `npm run db:deploy`. Para cambiar el esquema: `npm run db:migrate`.
- Tus tablas ya están creadas: modelos `PairingCode` y `FindMeCommand` en `prisma/schema.prisma`. Si las cambiás, hacelo con una migración nueva y avisame.
- Capas: uso `controller → service → repository`. Solo los `*.repository.ts` inyectan `PrismaService` (es global). Te propongo hacer lo mismo.
- Valor repetido en la base (ej. `code`): `isUniqueViolation(error)` → `src/database/unique-violation.error.ts`.
- `npm run test:e2e` necesita Docker: usa una base aparte (puerto 5433). `resetDatabase(app)` la vacía entre tests.

**Fase 3 lista — ya podés basarte en esta rama**
- Rutas protegidas: `@UseGuards(JwtAuthGuard)` en el controlador y `@CurrentUser() user: AuthenticatedUser` en el método → `src/common/auth/`. Sin token válido responde `401 UNAUTHORIZED`.
- Mascotas: importar `PetsModule` e inyectar `PetsService`. Tiene los 5 métodos acordados, con las firmas de este documento.
- `setDevice` responde `404 PET_NOT_FOUND` y `409 DEVICE_ALREADY_LINKED`. `PET_ALREADY_HAS_DEVICE` lo validás vos antes de llamarlo.
- Un `petId` que no es UUID también da `404 PET_NOT_FOUND`.
- Variables nuevas y obligatorias en `.env`: `JWT_SECRET` (mínimo 32 caracteres) y `JWT_EXPIRES_IN` (segundos).
- El login llega en la Fase 4. Mientras tanto podés firmar un token de prueba con `JwtService`: ejemplo en `test/jwt-auth.e2e-spec.ts`.

**Fase 4 lista — registro y login**
- Ya funcionan `POST /auth/register`, `POST /auth/login` y `GET /auth/me`. Para probar tus rutas: registrá un usuario y usá su `accessToken` como `Authorization: Bearer ...`.
- Para documentar errores en Swagger: `ProblemDto` → `src/common/errors/problem.dto.ts` (ej. `@ApiConflictResponse({ type: ProblemDto })`).

**Fase 5 lista — CRUD de mascotas (los 9 endpoints de Dev A están hechos)**
- Ya funcionan las 5 rutas de `/pets`. Para probar lo tuyo: registrar usuario → `POST /pets` → tus rutas sobre ese `petId`.
- Tus controladores (`pets/:petId/device`, `pets/:petId/find-me`, ...) no chocan con `PetsController`.
- `DELETE /pets/:petId` libera el `deviceId` y borra en cascada sus `find_me_commands`.
- Para documentar respuestas paginadas en Swagger: `PaginationMetaDto` → `src/common/pagination/pagination-meta.dto.ts`.
- Me falta solo el cierre: README y revisión final contra el contrato.

**Fase 6 lista — Dev A terminado**
- El `README.md` de la raíz ya tiene la sección "Backend" con mi parte. Agregá ahí la tuya (Ovenbird, dispositivos, variables `OVENBIRD_*`).
- El filtro de errores ahora respeta el status de las excepciones HTTP 5xx de Nest: `ServiceUnavailableException` sale como `503` (antes salía `500`).
- `JwtAuthGuard` rechaza tokens sin `sub` o sin `email`. Si firmás tokens de prueba, incluí los dos.
- Para la fase final: importá tus módulos en `src/app.module.ts` y sumá tus rutas a la lista de `test/openapi.e2e-spec.ts`.

**Cambio importante — los tests ahora corren con Jest, no con Vitest (lo pide la consigna)**
- Los comandos no cambian: `npm test`, `npm run test:e2e`, `npm run test:cov`. Después de bajar la rama, corré `npm install`.
- En tus tests: `import { jest } from '@jest/globals'` y `jest.fn()` en lugar de `vi.fn()`. `describe`, `it` y `expect` siguen siendo globales.
- Ejemplo de un service probado con su repositorio simulado: `src/pets/pets.service.spec.ts`.
- Si ya escribiste tests con Vitest, avisame y los paso.

---

## Fase 0 — Acuerdos iniciales (hacer juntos antes de bifurcar ramas)

- [x] Elegir ORM/query builder para **PostgreSQL** (ej. Prisma, TypeORM o Drizzle) e implementar las migraciones a partir del esquema definido abajo. → **Prisma 7.**
- [x] Acordar las 3 interfaces compartidas en `src/common/` (un único PR inicial o commit base en `main`):
  1. `AuthenticatedUser` (`{ id: string; email: string }`), decorador `@CurrentUser()` y firma de `JwtAuthGuard`.
  2. Excepción de dominio `AppProblemException` (RFC 9457) y DTO/helper de paginación `{ data, meta: { page, limit, total } }`.
  3. Interfaz/contrato de métodos públicos que exportará `PetsService` (ver sección de consideraciones).
- [x] Definir convención de variables de entorno en `backend/.env.example` (`PORT=3001`, `DATABASE_URL`, `JWT_SECRET`, `JWT_EXPIRES_IN`, `OVENBIRD_URL`, `OVENBIRD_CLIENT_ID`, `OVENBIRD_CLIENT_SECRET`, `FIND_ME_TTL_S=330`).
- [x] Decidir si mantener o quitar `@nestjs/observe` del scaffold actual (`src/app.module.ts` y `src/main.ts`) para evitar ruido en el arranque. → **Se quitó.**

---

## Esquema de Base de Datos (PostgreSQL)

Esquema mínimo que cubre las 14 rutas comunes y la variante Grupo 4 (`find-and-guide`). Usa `gen_random_uuid()` (nativo desde PostgreSQL 13) y `TIMESTAMPTZ` para serializar siempre en ISO 8601 UTC.

```sql
-- 1. Usuarios (Dev A)
CREATE TABLE users (
  id            UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  email         TEXT NOT NULL UNIQUE, -- normalizar a lowercase en AuthService
  password_hash TEXT NOT NULL,
  name          TEXT NOT NULL,
  phone         TEXT NULL,
  created_at    TIMESTAMPTZ NOT NULL DEFAULT NOW(),
  updated_at    TIMESTAMPTZ NOT NULL DEFAULT NOW()
);

-- 2. Mascotas y vínculo 1:1 con dispositivo Ovenbird (Dev A gestiona CRUD; Dev B vincula vía PetsService)
CREATE TABLE pets (
  id          UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  user_id     UUID NOT NULL REFERENCES users(id) ON DELETE CASCADE,
  name        TEXT NOT NULL,
  species     TEXT NOT NULL,          -- "dog" | "cat" | "other" (TEXT para compatibilidad con otros grupos)
  breed       TEXT NULL,
  birth_date  DATE NULL,              -- YYYY-MM-DD (aceptar ISO 8601 en DTO y normalizar a fecha)
  photo_url   TEXT NULL,
  device_id   TEXT NULL UNIQUE,       -- Postgres permite múltiples NULL y garantiza unicidad no nula (409 DEVICE_ALREADY_LINKED)
  created_at  TIMESTAMPTZ NOT NULL DEFAULT NOW(),
  updated_at  TIMESTAMPTZ NOT NULL DEFAULT NOW()
);

CREATE INDEX idx_pets_user_id ON pets (user_id);

-- 3. Códigos de emparejamiento generados por usuario (Dev B — para filtrar ventana de 10 min en GET /devices)
CREATE TABLE pairing_codes (
  id          UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  user_id     UUID NOT NULL REFERENCES users(id) ON DELETE CASCADE,
  code        TEXT NOT NULL UNIQUE,
  label       TEXT NULL,
  created_at  TIMESTAMPTZ NOT NULL DEFAULT NOW(),
  expires_at  TIMESTAMPTZ NOT NULL
);

CREATE INDEX idx_pairing_codes_user_expires ON pairing_codes (user_id, expires_at DESC);

-- 4. Registro de comandos find_me emitidos — Variante Grupo 4 (Dev B)
CREATE TABLE find_me_commands (
  command_id  TEXT PRIMARY KEY,       -- ID devuelto por Ovenbird (ob.commands.send)
  pet_id      UUID NOT NULL REFERENCES pets(id) ON DELETE CASCADE,
  device_id   TEXT NOT NULL,
  duration_s  SMALLINT NOT NULL CHECK (duration_s BETWEEN 0 AND 60),
  created_at  TIMESTAMPTZ NOT NULL DEFAULT NOW(),
  expires_at  TIMESTAMPTZ NOT NULL
);

CREATE INDEX idx_find_me_commands_pet_id ON find_me_commands (pet_id);
```

**Notas del esquema:**
- **Propiedad por tabla:** Dev A opera sobre `users` y `pets`; Dev B opera sobre `pairing_codes` y `find_me_commands` (y accede a `pets` únicamente mediante `PetsService`).
- **Convención SQL ↔ API:** columnas en `snake_case` en PostgreSQL y respuestas JSON en `camelCase` (`user_id` → no se expone en `Pet`, `device_id` → `deviceId`, `birth_date` → `birthDate`, `created_at` → `createdAt`, etc.).
- **Borrado de mascota (`DELETE /pets/:petId`):** al eliminar la fila en `pets`, el `device_id` queda libre automáticamente y `ON DELETE CASCADE` limpia sus `find_me_commands`.

---

## Dev A — Core de Dominio Local (Infraestructura, Auth y Mascotas)

### 1. Bootstrap, errores RFC 9457 y Swagger (`src/common/`, `src/main.ts`)
- [x] Configurar `@nestjs/config` con validación de variables de entorno al arranque.
- [x] Configurar `main.ts`: prefijo global `/api/v1`, `app.enableCors()`, puerto por `PORT` (default `3001`) y `new ValidationPipe({ whitelist: true, forbidNonWhitelisted: false, transform: true })`.
- [x] Implementar filtro global de excepciones **RFC 9457** (`Content-Type: application/problem+json`, estructura `{ type, title, status, detail, code, errors? }`), mapeando también errores de `ValidationPipe` a `errors: [{ field, message }]`.
- [x] Configurar Swagger/OpenAPI en `/api/docs` y `/api/docs-json` con esquema Bearer JWT.
- [x] Implementar `GET /api/v1/capabilities` (pública) devolviendo `{ apiVersion: "1", variants: ["find-and-guide"] }`.

### 2. Persistencia (`src/database/`)
- [x] Configurar conexión a **PostgreSQL**, migración inicial con el esquema definido arriba y guía (o `docker-compose.yml`) para levantarlo en local.

### 3. Autenticación y usuarios (`src/auth/`)
- [x] Implementar hashing seguro de contraseñas (`argon2` o `bcrypt`) y emisión/validación de JWT (`AuthToken`: `{ accessToken, tokenType: "Bearer", expiresIn }`). → **bcrypt.**
- [x] Implementar `JwtAuthGuard` y decorador `@CurrentUser()`.
- [x] `POST /api/v1/auth/register` (pública): validar `password >= 8`, devolver `201 AuthToken` o `409 EMAIL_ALREADY_EXISTS`.
- [x] `POST /api/v1/auth/login` (pública): devolver `200 AuthToken` (`@HttpCode(200)`) o `401 INVALID_CREDENTIALS`.
- [x] `GET /api/v1/auth/me` (Bearer): devolver `200 User` (`id`, `email`, `name`, `phone?`).

### 4. Mascotas (`src/pets/`)
- [x] `GET /api/v1/pets` (Bearer): listado paginado (`?page=1&limit=20`, `limit` `1..100`) filtrado estrictamente por `userId`.
- [x] `POST /api/v1/pets` (Bearer): crear mascota (`name`, `species`, opcionales `breed`, `birthDate`, `photoUrl`), responder `201 Pet`.
- [x] `GET /api/v1/pets/:petId` (Bearer): responder `200 Pet` o `404 PET_NOT_FOUND` (si no existe o es de otro usuario).
- [x] `PATCH /api/v1/pets/:petId` (Bearer): actualización parcial, responder `200 Pet` o `404 PET_NOT_FOUND`.
- [x] `DELETE /api/v1/pets/:petId` (Bearer): desvincular `deviceId` si tenía collar, borrar mascota y responder `204 No Content`.
- [x] Exportar desde `PetsModule` los métodos de servicio acordados para Dev B (búsqueda con validación de dueño, consulta de `deviceId`s vinculados y asignación/desasignación de `deviceId`).

### 5. Pruebas unitarias (Dev A)
- [x] Tests con Jest para `AuthService` (registro, email duplicado, login válido/inválido, `me`) y `PetsService` (CRUD, paginación, aislamiento entre usuarios, borrado con collar vinculado).

---

## Dev B — Integración IoT (Ovenbird, Dispositivos, Embed y Variante G4)

### 1. Módulo Ovenbird y traducción de errores (`src/ovenbird/`)
- [x] Instalar `@ovenbird/node` desde el tarball de la cátedra y registrar `OvenbirdModule.forRootAsync` leyendo `OVENBIRD_URL`, `OVENBIRD_CLIENT_ID` y `OVENBIRD_CLIENT_SECRET` (sin exponer secretos en logs ni respuestas).
- [x] Implementar traductor/filtro de errores del SDK a `AppProblemException` (RFC 9457):
  - `OvenbirdNotFoundError` → `404`
  - `OvenbirdValidationError` → `422`
  - `OvenbirdRateLimitError` → `429`
  - `OvenbirdAuthError` / red / `5xx` → `502`/`503` (mensaje genérico, sin detalles internos ni credenciales).

### 2. Emparejamiento, listado y vínculo de dispositivos (`src/devices/`)
- [x] `POST /api/v1/pairing-codes` (Bearer): llamar a `ob.pairing.createCode({ label })`, persistir `{ user_id, code, label, expires_at }` en `pairing_codes` y responder `201 { code, expiresAt }`.
- [x] `GET /api/v1/devices` (Bearer): consultar `ob.devices.list()` y filtrar para devolver solo:
  1. Dispositivos ya vinculados a mascotas del usuario autenticado (`petId` completo).
  2. Dispositivos sin vincular (`petId: null`) aparecidos dentro de la vigencia de 10 min de un registro en `pairing_codes` generado por ese usuario.
  - Soportar paginación `?page=1&limit=20` y serializar al modelo `Device`.
- [x] `PUT /api/v1/pets/:petId/device` (Bearer):
  - Validar pertenencia de `petId` (`404 PET_NOT_FOUND`) y existencia del dispositivo en Ovenbird (`404`).
  - Idempotente si la mascota ya tiene ese mismo `deviceId` (`200 Pet`).
  - `409 DEVICE_ALREADY_LINKED` si el `deviceId` pertenece a otra mascota.
  - `409 PET_ALREADY_HAS_DEVICE` si la mascota ya tiene otro `deviceId`.
  - Vincular y responder `200 Pet`.
- [x] `DELETE /api/v1/pets/:petId/device` (Bearer): validar pertenencia (`404 PET_NOT_FOUND`), desvincular y responder `204 No Content`.

### 3. Token de embebido para el mapa (`src/embed/`)
- [x] `POST /api/v1/embed-token` (Bearer): responder **`200`** (`@HttpCode(200)`) con `{ token, expiresAt }`.
  - Sin `deviceIds` ni `petId`: obtener todos los `deviceId` vinculados del usuario (`1..50`); si no tiene ninguno → `409 NO_LINKED_DEVICES`.
  - Con `petId` o `deviceIds`: verificar pertenencia estricta al usuario (`403`/`404` si incluye alguno ajeno).
  - Emitir token con `ob.embed.createToken` respetando `ttlS` (`1..3600`, default Ovenbird `900`).

### 4. Variante Grupo 4 — Buscar y guiar (`src/find-me/`)
- [x] `POST /api/v1/pets/:petId/find-me` (Bearer):
  - Validar `durationS` (opcional, entero `0..60`, default `10`).
  - Validar pertenencia de `petId` (`404 PET_NOT_FOUND`) y que tenga collar (`deviceId == null` → `409 PET_WITHOUT_DEVICE`).
  - Enviar comando asíncrono con `ob.commands.send` (DP `find_me`, `ttlS` default `330` configurable por env), registrar en `find_me_commands` y responder **`202 Accepted`** (`@HttpCode(202)`) con `FindMeCommand`.
  - Etiquetar operación en Swagger con `x-variant: "find-and-guide"`.
- [x] `GET /api/v1/pets/:petId/commands/:commandId` (Bearer):
  - Validar pertenencia de `petId` (`404 PET_NOT_FOUND`).
  - Verificar contra `find_me_commands` (y el `deviceId` actual de la mascota) que `commandId` corresponda a esa mascota; si no existe o no coincide → `404 COMMAND_NOT_FOUND`.
  - Consultar estado actual en `ob.commands.get(commandId)`, responder `200 CommandStatus` (`status`, `detail`, `updatedAt`) y etiquetar en Swagger con `x-variant: "find-and-guide"`.

### 5. Pruebas unitarias (Dev B)
- [x] Tests con Jest (con `@ovenbird/node` y `PetsService` mockeados) para:
  - Traducción de errores de `@ovenbird/node`.
  - `DevicesService` (ventana de 10 min en `GET /devices`, casos `409` e idempotencia en `PUT .../device`).
  - `EmbedService` (sin dispositivos `409`, filtrado por `petId`/`deviceIds`, dispositivo ajeno).
  - `FindMeService` (`202`, default `durationS=10`, `409 PET_WITHOUT_DEVICE`, validación de pertenencia en `GET .../commands/:commandId`).

---

## Fase final — Integración y verificación conjunta

- [x] Conectar todos los módulos en `src/app.module.ts` y correr `npm run lint`, `npm test` y `npm run build`.
- [ ] Probar el flujo punta a punta contra un **dispositivo virtual** de Ovenbird (`POST /v1/account/tenants/:id/virtual-device`), verificando que `POST /find-me` confirme en el acto (`status: "acked"`).
- [x] Verificar que `/api/docs-json` cumpla todas las rutas, códigos HTTP, modelos y `x-variant: "find-and-guide"`.
- [ ] Registrar `allowedOrigins` en el proyecto de Ovenbird (`http://localhost:3000`, `http://localhost:3001` y URLs de despliegue) para pruebas cruzadas con otros grupos.
- [x] Completar documentación del backend en el `README.md` raíz (levantado local, BD, variables de entorno y decisiones de RNFs). → **Dev A y Dev B hechos.**

---

## Consideraciones y puntos de coordinación entre ambos

1. **No compartir archivos de controladores aunque compartan prefijo `/pets`:**
   - Dev A implementa `PetsController` en `src/pets/pets.controller.ts`.
   - Dev B define sus propios controladores en sus módulos (`PetDeviceController` con `@Controller('pets/:petId/device')` en `src/devices/` y `FindMeController` con `@Controller('pets/:petId')` en `src/find-me/`). Así ninguno toca el controlador del otro.

2. **Contrato único de `PetsService` (frontera de datos):**
   Para que Dev B nunca consulte directo la tabla `Pet` ni duplique serialización, Dev A exporta en `PetsService` estos métodos acordados desde Fase 0:
   - `findOwnedPetOrThrow(userId: string, petId: string): Promise<PetEntity>` *(lanza `404 PET_NOT_FOUND`)*
   - `findByDeviceId(deviceId: string): Promise<PetEntity | null>`
   - `findLinkedPetsByUser(userId: string): Promise<PetEntity[]>`
   - `findAllLinkedDeviceMap(): Promise<Map<string, { petId: string; userId: string }>>` *(para `GET /devices`)*
   - `setDevice(userId: string, petId: string, deviceId: string | null): Promise<PetResponseDto>`
   - Dev B mockea esta interfaz en sus tests y desarrolla en paralelo sin esperar a que Dev A termine `src/pets/`.

3. **Unicidad de `pets.device_id` en PostgreSQL + idempotencia:**
   - El constraint `UNIQUE` sobre `pets.device_id` permite múltiples `NULL` y evita condiciones de carrera si dos usuarios vinculan el mismo collar a la vez (capturar código PostgreSQL `23505` como `409 DEVICE_ALREADY_LINKED`).

4. **Orden de entregas para no bloquearse:**
   - Prioridad 1 de **Dev A**: `src/common/` (RFC 9457, `JwtAuthGuard` + `@CurrentUser()`, paginación) y esquema de BD.
   - Prioridad 1 de **Dev B**: `src/ovenbird/` (SDK + traductor de errores) en paralelo usando las interfaces de Fase 0.

5. **Detalles de contrato fáciles de pasar por alto:**
   - **Códigos HTTP no por defecto en NestJS:** `@Post()` devuelve `201` por defecto; recordar agregar `@HttpCode(HttpStatus.OK)` en `POST /auth/login` y `POST /embed-token`, `@HttpCode(HttpStatus.ACCEPTED)` en `POST /pets/:petId/find-me`, y `@HttpCode(HttpStatus.NO_CONTENT)` en los `DELETE`.
   - **`ValidationPipe` tolerante:** `forbidNonWhitelisted` **debe ser `false`** para no rechazar campos extra que envíen frontends de otros grupos.
   - **Aislamiento de recursos:** ante un `petId` de otro usuario, devolver siempre `404 PET_NOT_FOUND` (nunca `403`, para no filtrar existencia).
   - **Dispositivo virtual en `GET /devices`:** verificar cómo devuelve Ovenbird `createdAt` del dispositivo virtual para asegurarse de que pueda vincularse en desarrollo (ej. generando un pairing code antes o verificando el criterio de ventana de 10 min).
   - **Serialización estricta:** todos los IDs como `string`, fechas en ISO 8601 UTC (`Z`) y propiedades en `camelCase`.

6. **Particularidades técnicas del proyecto ya creado en `backend/`:**
   - **ESM estricto (`"type": "module"` + `moduleResolution: "nodenext"`):** los imports relativos en TypeScript deben incluir extensión `.js` (como ya hace `src/app.module.ts`).
   - **Test runner = Jest:** lo pide la consigna. Como el proyecto es ESM, corre con la opción `--experimental-vm-modules` de Node, que ya está en los scripts (`npm test`). Mantener ambos suites en Jest para no duplicar configuración.
   - **Ramas sugeridas:** trabajar con PRs pequeños por módulo (`feat/backend-core-common`, `feat/backend-auth`, `feat/backend-pets`, `feat/backend-ovenbird`, `feat/backend-devices`, `feat/backend-find-me`) para evitar merges grandes en `app.module.ts`.
