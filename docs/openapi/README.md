# OpenAPI para Bruno (backend ↔ frontend)

`backend-api.yaml` describe el contrato REST `/api/v1` acordado para interoperabilidad:

- las **14 rutas comunes** (auth, mascotas, dispositivos, mapa y capabilities);
- las **2 rutas de la variante `find-and-guide`** del Grupo 4 (`POST /pets/{petId}/find-me` y `GET /pets/{petId}/commands/{commandId}`), marcadas con `x-variant: find-and-guide`.

No incluye las variantes de otros grupos: la documentación disponible solo las enumera, sin definir sus modelos de request/response.

## Importar en Bruno

1. En Bruno: **+ → Import Collection → OpenAPI**.
2. Seleccionar `docs/openapi/backend-api.yaml`.
3. Sugerencias al importar:
   - **Folder arrangement:** `Tags`.
   - **Naming requests:** `operationId` o `Summary`.
   - Activar **Set authentication at collection level**. Las operaciones públicas (`/auth/register`, `/auth/login`, `/capabilities`) declaran `security: []`, por lo que no envían Bearer.

## Uso

- El servidor por defecto es `http://localhost:3001/api/v1`. Si el backend corre en otro puerto, editar `servers[0].url` en el YAML o el valor de SERVER_URL en Bruno.
- Para las rutas protegidas, ejecutar primero `login` o `register` y copiar `accessToken` en la configuración Bearer de la colección.
- `/capabilities` solo anuncia la variante implementada. El frontend trata un `404` de ese endpoint como `variants: []`.
- Algunas rutas del contrato todavía no están implementadas en el scaffold actual del backend; en ese caso responderán `404` hasta que se agreguen.
