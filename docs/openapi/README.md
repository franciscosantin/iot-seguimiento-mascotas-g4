# OpenAPI para Bruno

Dos colecciones importables desde **+ → Import Collection → OpenAPI**.

## API del backend (backend ↔ frontend)

`backend-api.yaml` describe el contrato REST `/api/v1` acordado para interoperabilidad:

- las **14 rutas comunes** (auth, mascotas, dispositivos, mapa y capabilities);
- las **2 rutas de la variante `find-and-guide`** del Grupo 4 (`POST /pets/{petId}/find-me` y `GET /pets/{petId}/commands/{commandId}`), marcadas con `x-variant: find-and-guide`.

No incluye las variantes de otros grupos: la documentación disponible solo las enumera, sin definir sus modelos de request/response.

### Importar

1. Seleccionar `docs/openapi/backend-api.yaml`.
2. Sugerencias al importar:
   - **Folder arrangement:** `Tags`.
   - **Naming requests:** `operationId` o `Summary`.
   - Activar **Set authentication at collection level**. Las operaciones públicas (`/auth/register`, `/auth/login`, `/capabilities`) declaran `security: []`, por lo que no envían Bearer.

### Uso

- El servidor por defecto es `http://localhost:3001/api/v1`. Si el backend corre en otro puerto, editar `servers[0].url` en el YAML o el valor de SERVER_URL en Bruno.
- Para las rutas protegidas, ejecutar primero `login` o `register` y copiar `accessToken` en la configuración Bearer de la colección.
- `/capabilities` solo anuncia la variante implementada. El frontend trata un `404` de ese endpoint como `variants: []`.
- Algunas rutas del contrato todavía no están implementadas en el scaffold actual del backend; en ese caso responderán `404` hasta que se agreguen.

## Ovenbird Cloud

`ovenbird-cloud-api.json` es la especificación pública descargada de <https://iotplatform.ovenbirdconsulting.com.ar/openapi.json>, la misma que alimenta <https://iotplatform.ovenbirdconsulting.com.ar/docs>. Cubre **36 paths**: autenticación, devices, comandos, ingest, bridge, app, pairing, embed, admin, account y webhooks.

El archivo se conserva igual que la publicación oficial, con una única adición: `servers[0]` apunta a `https://iotplatform.ovenbirdconsulting.com.ar`, porque el documento original no declara servidores y Bruno necesita uno para armar las URLs.

### Importar

1. Seleccionar `docs/openapi/ovenbird-cloud-api.json`.
2. Sugerencias al importar:
   - **Folder arrangement:** `Tags`.
   - **Naming requests:** `operationId` (el contrato usa nombres como `DevicesController_list`).
   - **No** activar una única autenticación global: hay dos esquemas (`bearer` JWT y `admin` con header `X-Admin-Key`) y varias rutas públicas. Bruno respeta la `security` declarada en cada operación.

### Uso

- `POST /v1/auth/token` toma `grantType`, `clientId` y `clientSecret`, y devuelve `accessToken`. Guardar el secreto como variable secreta de Bruno; no commitearlo.
- Las rutas `/v1/embed/*` son las que consume `@ovenbird/react` desde el navegador con el token emitido por nuestro backend. Su `Origin` debe estar en `allowedOrigins` del proyecto.
- Las rutas `/v1/admin/*` requieren `X-Admin-Key`; no son aptas para el frontend.
