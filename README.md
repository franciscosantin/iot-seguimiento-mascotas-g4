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
