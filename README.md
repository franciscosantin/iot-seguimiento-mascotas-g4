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
