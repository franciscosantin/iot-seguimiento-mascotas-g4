# Ovenbird Cloud — Documentación y API

Copia en Markdown de la documentación de la plataforma IoT Ovenbird (https://iotplatform.ovenbirdconsulting.com.ar), tomada el 2026-11-21.

## Índice

- Comenzar
  - [Ovenbird Cloud](#ovenbird-cloud)
  - [Inicio rápido](#inicio-rápido)
- Desarrollo en la nube
  - [Proyecto y credenciales](#proyecto-y-credenciales)
  - [Dispositivo virtual](#dispositivo-virtual)
- Conexión del dispositivo
  - [Emparejamiento](#emparejamiento)
  - [Perfil BLE v1](#perfil-ble-v1)
  - [MQTT](#mqtt)
- SDK
  - [Node.js](#nodejs)
  - [React](#react)
- Referencia
  - [Referencia de API](#referencia-de-api)
  - [Productos y puntos de datos](#productos-y-puntos-de-datos)
  - [Códigos de error](#códigos-de-error)
- [Endpoints (OpenAPI / Swagger)](#endpoints-openapi--swagger)
- [Anexos: archivos del perfil BLE](#anexos-archivos-del-perfil-ble)

---

## Ovenbird Cloud

*Comenzar* · Fuente: <https://iotplatform.ovenbirdconsulting.com.ar/plataforma>

Ovenbird Cloud es la plataforma de desarrollo para productos conectados. Centraliza dispositivos, puntos de datos y comandos, y ofrece SDK para servicios y aplicaciones.

| Capacidad | Descripción |
| --- | --- |
| Cloud API `/v1` | Autenticación del proyecto con `client_credentials`. Dispositivos, comandos, eventos y webhooks. |
| App API `/v1/embed` | Estado, historial y actualizaciones para la aplicación, con un token de alcance limitado. |
| MQTT `/mqtt` | Canal del dispositivo para reportes, estado y comandos. |

> Las credenciales del proyecto permanecen en el servidor. La aplicación opera con un token de acceso limitado a los dispositivos indicados.

---

## Inicio rápido

*Comenzar* · Fuente: <https://iotplatform.ovenbirdconsulting.com.ar/plataforma/inicio>

1. Cree el proyecto con los datos de la empresa y al menos un origen autorizado. Guarde `clientId` y `clientSecret`.
2. Configure el servicio con `OVENBIRD_URL`, `OVENBIRD_CLIENT_ID` y `OVENBIRD_CLIENT_SECRET`.
3. Instale [@ovenbird/node](https://iotplatform.ovenbirdconsulting.com.ar/descargas/ovenbird-node-1.0.0.tgz) y emita el token de la aplicación con `embed.createToken`.
4. En la aplicación, instale [@ovenbird/react](https://iotplatform.ovenbirdconsulting.com.ar/descargas/ovenbird-react-1.0.0.tgz) con la URL pública y el token que entrega su servicio.

### Variables de entorno

| Nombre | Descripción |
| --- | --- |
| `OVENBIRD_URL` | Endpoint de la Cloud API. Solo servidor. `https://iotplatform.ovenbirdconsulting.com.ar` |
| `OVENBIRD_CLIENT_ID` | Identificador del proyecto. Solo servidor. |
| `OVENBIRD_CLIENT_SECRET` | Clave del proyecto. Solo servidor. Se muestra una sola vez. |
| `NEXT_PUBLIC_OVENBIRD_URL` | Endpoint público que usa la aplicación. |

---

## Proyecto y credenciales

*Desarrollo en la nube* · Fuente: <https://iotplatform.ovenbirdconsulting.com.ar/plataforma/proyecto>

Un proyecto reúne los dispositivos, los orígenes autorizados y las credenciales de integración. La cuenta que lo crea queda como propietaria.

### Alta

`POST /v1/account/tenants` exige nombre, dirección y país de la persona, los mismos datos de la empresa, y entre 1 y 10 orígenes. Un origen es una URL `http` o `https`, sin usuario, sin ruta y sin parámetros.

La respuesta incluye `clientId` y `clientSecret`. El secreto no vuelve a mostrarse.

### Token del integrador

```http
POST /v1/auth/token
{
  "grantType": "client_credentials",
  "clientId": "...",
  "clientSecret": "..."
}
```

Las llamadas de servidor no envían `Origin` y no quedan bloqueadas por esa ausencia. Si el navegador envía `Origin`, debe coincidir con un origen del proyecto.

### Colaboradores

`POST /v1/account/tenants/:id/invites` registra el correo. Si la cuenta ya existe, el acceso queda activo. Si no existe, la invitación permanece pendiente hasta el registro con ese correo.

---

## Dispositivo virtual

*Desarrollo en la nube* · Fuente: <https://iotplatform.ovenbirdconsulting.com.ar/plataforma/virtual>

Cada proyecto admite un dispositivo virtual del modelo Collar (`ob.lora.unit`). Sirve para probar la API, el SDK y el mapa sin un equipo físico.

`POST /v1/account/tenants/:id/virtual-device` recibe el nombre. Un segundo dispositivo virtual responde `409`. Otro modelo responde `422`.

Queda en línea para la cuenta propietaria, los colaboradores del proyecto y el token de integración. Otras cuentas no lo ven. Los comandos se confirman en el acto.

El estado inicial incluye ubicación, batería, enlace y versión de firmware.

---

## Emparejamiento

*Conexión del dispositivo* · Fuente: <https://iotplatform.ovenbirdconsulting.com.ar/plataforma/emparejamiento>

El servicio del proyecto crea el código. La aplicación lo ingresa junto con el producto y el UID del equipo.

```ts
const { code } = await ob.pairing.createCode({ label: 'Unidad 01' });

await fetch(baseUrl + '/v1/app/pair', {
  method: 'POST',
  headers: { 'content-type': 'application/json' },
  body: JSON.stringify({
    code,
    productId: 'ob.lora.unit',
    uid: 'A1B2C3D4E5F6',
    name: 'Unidad 01',
  }),
});
```

El código vence a los 10 minutos y admite un solo uso. La respuesta incluye `deviceId`, `bridgeToken`, el nombre del proyecto y `apiBaseUrl`. Con `bridgeToken` el dispositivo informa por `POST /v1/ingest` y confirma comandos.

Una nueva activación del mismo UID conserva los tokens ya emitidos. Si el UID pertenece a otro producto, la API responde `product_mismatch`.

---

## Perfil BLE v1

*Conexión del dispositivo* · Fuente: <https://iotplatform.ovenbirdconsulting.com.ar/plataforma/ble>

Contrato entre la unidad del usuario y Ovenbird Smart. La unidad es el periférico GATT y la aplicación es el central. Los valores multibyte van en little-endian. `PROTO_VERSION` vale 1.

[ble-test-vectors.json](https://iotplatform.ovenbirdconsulting.com.ar/descargas/ble-test-vectors.json) · [ble_profile.h](https://iotplatform.ovenbirdconsulting.com.ar/descargas/ble_profile.h)

El anuncio usa el nombre `OB-` más los últimos 4 caracteres hexadecimales del UID, e incluye el UUID de servicio. El intervalo de publicidad es de 100 a 500 ms.

Servicio Ovenbird `6f76656e-6269-7264-0001-000000000000`.

| Característica | UUID | Propiedades | Formato |
| --- | --- | --- | --- |
| PRODUCT_ID | `6f76656e-6269-7264-0002-000000000000` | read | UTF-8, valor fijo `ob.lora.unit` |
| DEVICE_UID | `6f76656e-6269-7264-0003-000000000000` | read | 6 bytes, MAC en orden de impresión |
| PROTO_VERSION | `6f76656e-6269-7264-0004-000000000000` | read | uint8, valor 1 |
| FW_VERSION | `6f76656e-6269-7264-0005-000000000000` | read | UTF-8, máx. 16 bytes |
| LOCATION | `6f76656e-6269-7264-0010-000000000000` | read, notify | 16 bytes |
| STATUS | `6f76656e-6269-7264-0011-000000000000` | read, notify | 8 bytes |
| COMMAND | `6f76656e-6269-7264-0020-000000000000` | write | 5 bytes |
| COMMAND_ACK | `6f76656e-6269-7264-0021-000000000000` | notify | 3 bytes |

### LOCATION

| Offset | Tipo | Campo |
| --- | --- | --- |
| 0 | int32 | `lat_e7`, grados × 10⁷ |
| 4 | int32 | `lon_e7`, grados × 10⁷ |
| 8 | uint16 | `hdop_x100`; `0xFFFF` = desconocido |
| 10 | uint8 | `fix`: 0 sin fix, 2 = 2D, 3 = 3D |
| 11 | uint8 | reservado, 0 |
| 12 | uint32 | `ts`, segundos Unix UTC; 0 = desconocido |

Si `fix` es 0, la latitud y la longitud van en 0 y la aplicación no dibuja la posición.

### STATUS

| Offset | Tipo | Campo |
| --- | --- | --- |
| 0 | uint8 | `battery_pct` del collar, 0..100; 255 = desconocido |
| 1 | int8 | `link_rssi_dbm` |
| 2 | int8 | `link_snr_db` |
| 3 | uint8 | `flags`, bit 0 = `collar_online` |
| 4 | uint16 | `seq`, módulo 65536 |
| 6 | uint16 | `age_s`, saturado en 65535 |

### COMMAND y COMMAND_ACK

La aplicación escribe 5 bytes: `cmd_id` uint16, `opcode` uint8 (`1` = `find_me`, `2` = `set_interval`) y `arg` uint16 en segundos. La unidad responde con 3 bytes: `cmd_id` y `result` (0 ok, 1 ocupado, 2 no soportado, 3 sin respuesta del collar).

### Equivalencia con los puntos de datos

| BLE | DP `ob.lora.unit` |
| --- | --- |
| LOCATION | `location { lat, lon, hdop, fix }` |
| batería, RSSI, SNR, bit 0 | `battery_pct`, `link_rssi_dbm`, `link_snr_db`, `collar_online` |
| FW_VERSION | `fw_version` |
| opcode 1 y 2 | `find_me` y `report_interval_s` |

Al conectar, la aplicación lee las cuatro características fijas y se suscribe a LOCATION, STATUS y COMMAND_ACK. La unidad envía enseguida el último valor conocido. Hay un solo central a la vez. El enlace con el collar por LoRa sigue aunque no haya un teléfono conectado.

---

## MQTT

*Conexión del dispositivo* · Fuente: <https://iotplatform.ovenbirdconsulting.com.ar/plataforma/mqtt>

El canal público es MQTT sobre WebSocket seguro: `wss://iotplatform.ovenbirdconsulting.com.ar/mqtt`, subprotocolo `mqtt`.

El identificador de cliente y el usuario son el UUID del dispositivo. La contraseña es la clave del dispositivo. El tema no incluye el proyecto: la nube lo resuelve al autenticar la credencial. Un dispositivo solo opera sobre sus temas.

| Tema | Dirección |
| --- | --- |
| `ob/v1/{uuid}/up` | Reportes del dispositivo. |
| `ob/v1/{uuid}/ack` | Confirmación de un comando. |
| `ob/v1/{uuid}/status` | Conexión y última voluntad. |
| `ob/v1/{uuid}/down` | Comandos hacia el dispositivo. |
| `ob/v1/{uuid}/err` | Rechazo, por ejemplo `rate_limited`. |

```json
{
  "seq": 41,
  "ts": 1762776000,
  "dps": {
    "location": { "lat": -38.0055, "lon": -57.5426, "fix": "3d", "hdop": 1.2 },
    "battery_pct": 87
  }
}
```

La frecuencia máxima es un reporte por segundo y por dispositivo. Un `seq` repetido se descarta. Si un reporte mezcla puntos válidos e inválidos, se guardan los válidos.

---

## Node.js

*SDK* · Fuente: <https://iotplatform.ovenbirdconsulting.com.ar/plataforma/node>

SDK de nube para Node.js 20 o superior, en ESM y CommonJS. Renueva la sesión ante un 401 y reintenta fallos de red, respuestas 429 y errores 5xx. Los errores de validación no se reintentan.

### Instalación

Descargue [ovenbird-node-1.0.0.tgz](https://iotplatform.ovenbirdconsulting.com.ar/descargas/ovenbird-node-1.0.0.tgz) e instálelo en el servicio. El paquete no está en el registro público de npm.

```bash
npm install https://iotplatform.ovenbirdconsulting.com.ar/descargas/ovenbird-node-1.0.0.tgz
```

```ts
import { OvenbirdClient } from '@ovenbird/node';

const ob = new OvenbirdClient({
  baseUrl: process.env.OVENBIRD_URL,
  clientId: process.env.OVENBIRD_CLIENT_ID,
  clientSecret: process.env.OVENBIRD_CLIENT_SECRET,
});

const page = await ob.devices.list({ limit: 50 });
const status = await ob.devices.status(page.items[0].deviceId);
```

| Método | Descripción |
| --- | --- |
| `devices.list / get / update / remove` | Gestión de dispositivos. |
| `devices.status / history` | Estado actual e historial. `history` requiere `dp`. |
| `commands.send / get / waitForAck` | Envío y espera de confirmación. |
| `events.subscribe` | Reportes, conexión y comandos. Reanuda con `Last-Event-ID`. |
| `pairing.createCode` | Código de un solo uso, vigente 10 minutos. |
| `embed.createToken` | Token de aplicación, de 1 a 50 dispositivos. |

### NestJS

`OvenbirdModule.forRoot` registra `OvenbirdService`. También existe `forRootAsync`.

```ts
import { Module } from '@nestjs/common';
import { OvenbirdModule } from '@ovenbird/node/nest';

@Module({
  imports: [
    OvenbirdModule.forRoot({
      baseUrl: process.env.OVENBIRD_URL,
      clientId: process.env.OVENBIRD_CLIENT_ID,
      clientSecret: process.env.OVENBIRD_CLIENT_SECRET,
    }),
  ],
})
export class AppModule {}
```

---

## React

*SDK* · Fuente: <https://iotplatform.ovenbirdconsulting.com.ar/plataforma/react>

SDK de aplicación para React 18. En Next.js, declare el paquete en `transpilePackages`. `OvenbirdProvider` recibe la URL pública y `getToken`, y renueva el token ante un 401.

### Instalación

Descargue [ovenbird-react-1.0.0.tgz](https://iotplatform.ovenbirdconsulting.com.ar/descargas/ovenbird-react-1.0.0.tgz) e instálelo en la aplicación. El paquete no está en el registro público de npm.

```bash
npm install https://iotplatform.ovenbirdconsulting.com.ar/descargas/ovenbird-react-1.0.0.tgz
```

```tsx
'use client';
import { DeviceMap, OvenbirdProvider, useDevices } from '@ovenbird/react';

export function Board() {
  return (
    <OvenbirdProvider
      baseUrl={process.env.NEXT_PUBLIC_OVENBIRD_URL}
      getToken={async () => {
        const response = await fetch('/api/ovenbird/embed-token');
        const body = await response.json();
        return body.token;
      }}
    >
      <Mapa />
    </OvenbirdProvider>
  );
}
```

| Componente | Descripción |
| --- | --- |
| `useDevices` | Lista de dispositivos del token. |
| `useDeviceStatus` | Estado actual y cambios en vivo. |
| `useDeviceHistory` | Serie de un punto de datos. |
| `DeviceMap` | Mapa. Omite posiciones con `fix: none`. |
| `OnlineBadge`, `BatteryIndicator`, `ProximityGauge`, `DeviceCard` | Estado, batería, proximidad y ficha. |

---

## Referencia de API

*Referencia* · Fuente: <https://iotplatform.ovenbirdconsulting.com.ar/plataforma/api>

La referencia interactiva está en [/docs](https://iotplatform.ovenbirdconsulting.com.ar/docs). El contrato completo está en [/openapi.json](https://iotplatform.ovenbirdconsulting.com.ar/openapi.json).

| Operación | Uso |
| --- | --- |
| `POST /v1/auth/token` | Access token del proyecto. |
| `GET /v1/devices` | Dispositivos del proyecto. |
| `POST /v1/pairing/codes` | Código de emparejamiento. |
| `POST /v1/app/pair` | Canje del código desde la aplicación. |
| `POST /v1/ingest` | Reportes con el token del dispositivo. |
| `POST /v1/devices/:id/commands` | Comando de escritura. |
| `GET /v1/events/stream` | Eventos del proyecto. |
| `POST /v1/embed/tokens` | Token de la aplicación. `ttlS` de 1 a 3600. El valor predeterminado es 900. |
| `GET /v1/embed/devices` | Dispositivos incluidos en el token. |
| `POST /v1/webhooks` | Aviso firmado de reportes, conexión y comandos. |

Un dispositivo fuera del token de aplicación responde 404.

[Abrir referencia](https://iotplatform.ovenbirdconsulting.com.ar/docs)

---

## Productos y puntos de datos

*Referencia* · Fuente: <https://iotplatform.ovenbirdconsulting.com.ar/plataforma/productos>

Cada producto publica un catálogo cerrado. Un reporte puede incluir solo una parte de los puntos. `location` admite `lat`, `lon` y, de forma opcional, `hdop` y `fix` (`none`, `2d`, `3d`). El mapa no representa `fix: none`.

| Producto | Reporte | Escritura |
| --- | --- | --- |
| `ob.lora.unit`<br>Collar | `location`, `battery_pct`, `link_rssi_dbm`, `link_snr_db`, `collar_online`, `fw_version` | `report_interval_s` (5–3600), `find_me` (0–60) |
| `ob.collar.wifi`<br>Collar Wi-Fi con GPS † | `location`, `battery_pct`, `fw_version` | `report_interval_s` (5–3600), `find_me` (0–60) |
| `ob.beacon.scanner`<br>Escáner de proximidad BLE † | `tag_id`, `rssi_dbm`, `zone`, `distance_est_m`, `fw_version` | `report_interval_s` (1–600) |

† Fila deshabilitada (en gris) en la página original.

`zone` admite `near`, `mid`, `far` y `lost`.

---

## Códigos de error

*Referencia* · Fuente: <https://iotplatform.ovenbirdconsulting.com.ar/plataforma/errores>

| Clase | Condición |
| --- | --- |
| `OvenbirdError` | Respuesta de error. Incluye `status`, `code`, `message` y `details`. |
| `OvenbirdAuthError` | 401. El cliente renueva el access token y reintenta una vez. |
| `OvenbirdNotFoundError` | 404. Recurso inexistente o fuera de alcance. |
| `OvenbirdValidationError` | 422. El punto de datos no corresponde al producto. |
| `OvenbirdRateLimitError` | 429. Incluye `retryAfterMs` y respeta `Retry-After`. |

`commands.waitForAck` termina con error si el comando pasa a `failed` o `expired`, o si vence la espera.

---

## Endpoints (OpenAPI / Swagger)

Fuente: <https://iotplatform.ovenbirdconsulting.com.ar/docs> (Swagger UI) · especificación: <https://iotplatform.ovenbirdconsulting.com.ar/openapi.json>

**Ovenbird Cloud** 1.0.0 — API de la plataforma IoT Ovenbird. OpenAPI 3.0.0.

La especificación publicada no trae descripciones de las operaciones ni esquemas de respuesta salvo donde se indica; lo que sigue es todo lo que declara.

### Autenticación

| Esquema | Tipo | Cómo se envía |
| --- | --- | --- |
| `bearer` | HTTP bearer (JWT) | `Authorization: Bearer <token>` |
| `admin` | API key | cabecera `X-Admin-Key` |

### Resumen de endpoints

| Tag | Método | Ruta | Seguridad |
| --- | --- | --- | --- |
| health | GET | `/healthz` | — |
| auth | POST | `/v1/auth/token` | — |
| events | GET | `/v1/events/stream` | `bearer` |
| embed | GET | `/v1/embed/stream` | `bearer` |
| embed | POST | `/v1/embed/tokens` | `bearer` |
| embed | GET | `/v1/embed/devices` | `bearer` |
| embed | GET | `/v1/embed/devices/{deviceId}/status` | `bearer` |
| embed | GET | `/v1/embed/devices/{deviceId}/history` | `bearer` |
| devices | GET | `/v1/devices` | `bearer` |
| devices | GET | `/v1/devices/{deviceId}` | `bearer` |
| devices | PATCH | `/v1/devices/{deviceId}` | `bearer` |
| devices | DELETE | `/v1/devices/{deviceId}` | `bearer` |
| devices | GET | `/v1/devices/{deviceId}/status` | `bearer` |
| devices | GET | `/v1/devices/{deviceId}/history` | `bearer` |
| devices | POST | `/v1/devices/{deviceId}/commands` | `bearer` |
| devices | GET | `/v1/commands/{commandId}` | `bearer` |
| bridge | POST | `/v1/ingest` | `bearer` |
| bridge | GET | `/v1/bridge/commands` | `bearer` |
| bridge | POST | `/v1/bridge/commands/{commandId}/ack` | `bearer` |
| bridge | GET | `/v1/app/devices` | `bearer` |
| bridge | GET | `/v1/app/devices/{deviceId}/history` | `bearer` |
| pairing | POST | `/v1/pairing/codes` | `bearer` |
| pairing | POST | `/v1/app/pair` | — |
| admin | POST | `/v1/admin/tenants` | `admin` |
| admin | GET | `/v1/admin/tenants` | `admin` |
| admin | POST | `/v1/admin/tenants/{tenantId}/rotate-secret` | `admin` |
| admin | POST | `/v1/admin/tenants/{tenantId}/licenses` | `admin` |
| admin | GET | `/v1/admin/tenants/{tenantId}/devices` | `admin` |
| account | POST | `/v1/account/register` | — |
| account | POST | `/v1/account/login` | — |
| account | POST | `/v1/account/reset` | — |
| account | GET | `/v1/account/me` | `bearer` |
| account | GET | `/v1/account/tenants` | `bearer` |
| account | POST | `/v1/account/tenants` | `bearer` |
| account | GET | `/v1/account/tenants/{tenantId}/invites` | `bearer` |
| account | POST | `/v1/account/tenants/{tenantId}/invites` | `bearer` |
| account | POST | `/v1/account/tenants/{tenantId}/virtual-device` | `bearer` |
| account | GET | `/v1/account/devices` | `bearer` |
| account | GET | `/v1/account/pets` | `bearer` |
| account | PATCH | `/v1/account/pets` | `bearer` |
| webhooks | GET | `/v1/webhooks` | `bearer` |
| webhooks | POST | `/v1/webhooks` | `bearer` |
| webhooks | DELETE | `/v1/webhooks/{webhookId}` | `bearer` |

### health

#### GET `/healthz`

- **operationId:** `HealthController_health`
- **Autenticación:** ninguna

**Respuestas**

- `200` — `application/json`

| Campo | Tipo | Notas |
| --- | --- | --- |
| `status` | string | ejemplo: `"ok"` |

### auth

#### POST `/v1/auth/token`

- **operationId:** `AuthController_token`
- **Autenticación:** ninguna

**Cuerpo** (`application/json`, requerido)

| Campo | Tipo | Requerido | Notas |
| --- | --- | --- | --- |
| `clientId` | string | sí |  |
| `clientSecret` | string | sí |  |
| `grantType` | string | sí | valores: `client_credentials` |

**Respuestas**

- `200` — `application/json`

| Campo | Tipo | Notas |
| --- | --- | --- |
| `accessToken` | string |  |
| `tokenType` | string | ejemplo: `"Bearer"` |
| `expiresIn` | integer | ejemplo: `3600` |

### events

#### GET `/v1/events/stream`

- **operationId:** `EventsController_stream`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `last-event-id` | header | string | sí |
| `types` | query | string | no |
| `deviceId` | query | string | no |

**Respuestas**

- `200` — sin esquema declarado

### embed

#### GET `/v1/embed/stream`

- **operationId:** `EmbedEventsController_stream`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `last-event-id` | header | string | sí |
| `types` | query | string | sí |
| `deviceId` | query | string | sí |

**Respuestas**

- `200` — sin esquema declarado

#### POST `/v1/embed/tokens`

- **operationId:** `EmbedController_create`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Cuerpo** (`application/json`, requerido)

| Campo | Tipo | Requerido | Notas |
| --- | --- | --- | --- |
| `deviceIds` | array<string> | sí |  |
| `ttlS` | integer | no | máximo 3600 |

**Respuestas**

- `201` — sin esquema declarado

#### GET `/v1/embed/devices`

- **operationId:** `EmbedController_list`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Respuestas**

- `200` — sin esquema declarado

#### GET `/v1/embed/devices/{deviceId}/status`

- **operationId:** `EmbedController_status`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `deviceId` | path | string | sí |

**Respuestas**

- `200` — sin esquema declarado

#### GET `/v1/embed/devices/{deviceId}/history`

- **operationId:** `EmbedController_history`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `deviceId` | path | string | sí |

**Respuestas**

- `200` — sin esquema declarado

### devices

#### GET `/v1/devices`

- **operationId:** `DevicesController_list`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Respuestas**

- `200` — sin esquema declarado

#### GET `/v1/devices/{deviceId}`

- **operationId:** `DevicesController_get`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `deviceId` | path | string | sí |

**Respuestas**

- `200` — sin esquema declarado

#### PATCH `/v1/devices/{deviceId}`

- **operationId:** `DevicesController_update`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `deviceId` | path | string | sí |

**Cuerpo** (`application/json`, requerido)

| Campo | Tipo | Requerido | Notas |
| --- | --- | --- | --- |
| `name` | string | no |  |
| `metadata` | object | no |  |

**Respuestas**

- `200` — sin esquema declarado

#### DELETE `/v1/devices/{deviceId}`

- **operationId:** `DevicesController_remove`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `deviceId` | path | string | sí |

**Respuestas**

- `204` — sin esquema declarado

#### GET `/v1/devices/{deviceId}/status`

- **operationId:** `DevicesController_status`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `deviceId` | path | string | sí |

**Respuestas**

- `200` — sin esquema declarado

#### GET `/v1/devices/{deviceId}/history`

- **operationId:** `DevicesController_history`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `deviceId` | path | string | sí |

**Respuestas**

- `200` — sin esquema declarado

#### POST `/v1/devices/{deviceId}/commands`

- **operationId:** `DevicesController_command`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `deviceId` | path | string | sí |

**Cuerpo** (`application/json`, requerido)

| Campo | Tipo | Requerido | Notas |
| --- | --- | --- | --- |
| `dps` | object | sí |  |
| `ttlS` | integer | no |  |

**Respuestas**

- `201` — sin esquema declarado

#### GET `/v1/commands/{commandId}`

- **operationId:** `DevicesController_commandGet`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `commandId` | path | string | sí |

**Respuestas**

- `200` — sin esquema declarado

### bridge

#### POST `/v1/ingest`

- **operationId:** `BridgeController_postIngest`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Cuerpo** (`application/json`, requerido)

| Campo | Tipo | Requerido | Notas |
| --- | --- | --- | --- |
| `reports` | array<object> | sí |  |
| `reports[].seq` | integer | no |  |
| `reports[].ts` | integer | no |  |
| `reports[].dps` | object | no |  |

**Respuestas**

- `200` — sin esquema declarado

#### GET `/v1/bridge/commands`

- **operationId:** `BridgeController_poll`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `wait` | query | string | sí |

**Respuestas**

- `200` — sin esquema declarado

#### POST `/v1/bridge/commands/{commandId}/ack`

- **operationId:** `BridgeController_ack`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `commandId` | path | string | sí |

**Cuerpo** (`application/json`, requerido)

| Campo | Tipo | Requerido | Notas |
| --- | --- | --- | --- |
| `result` | string | sí | valores: `ok`, `error` |
| `detail` | string | no |  |

**Respuestas**

- `200` — sin esquema declarado

#### GET `/v1/app/devices`

- **operationId:** `BridgeController_devicesOfBridge`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Respuestas**

- `200` — sin esquema declarado

#### GET `/v1/app/devices/{deviceId}/history`

- **operationId:** `BridgeController_history`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `deviceId` | path | string | sí |

**Respuestas**

- `200` — sin esquema declarado

### pairing

#### POST `/v1/pairing/codes`

- **operationId:** `PairingController_createCode`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Cuerpo** (`application/json`, requerido)

| Campo | Tipo | Requerido | Notas |
| --- | --- | --- | --- |
| `label` | string | no |  |

**Respuestas**

- `201` — sin esquema declarado

#### POST `/v1/app/pair`

- **operationId:** `PairingController_pair`
- **Autenticación:** ninguna

**Cuerpo** (`application/json`, requerido)

| Campo | Tipo | Requerido | Notas |
| --- | --- | --- | --- |
| `code` | string | sí |  |
| `productId` | string | sí |  |
| `uid` | string | sí |  |
| `name` | string | no |  |

**Respuestas**

- `200` — sin esquema declarado

### admin

#### POST `/v1/admin/tenants`

- **operationId:** `AdminController_createTenant`
- **Autenticación:** cabecera `X-Admin-Key`

**Cuerpo** (`application/json`, requerido)

| Campo | Tipo | Requerido | Notas |
| --- | --- | --- | --- |
| `name` | string | sí |  |
| `allowedOrigins` | array<string> | no |  |

**Respuestas**

- `201` — sin esquema declarado

#### GET `/v1/admin/tenants`

- **operationId:** `AdminController_listTenants`
- **Autenticación:** cabecera `X-Admin-Key`

**Respuestas**

- `200` — sin esquema declarado

#### POST `/v1/admin/tenants/{tenantId}/rotate-secret`

- **operationId:** `AdminController_rotate`
- **Autenticación:** cabecera `X-Admin-Key`

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `tenantId` | path | string | sí |

**Respuestas**

- `200` — sin esquema declarado

#### POST `/v1/admin/tenants/{tenantId}/licenses`

- **operationId:** `AdminController_licenses`
- **Autenticación:** cabecera `X-Admin-Key`

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `tenantId` | path | string | sí |

**Cuerpo** (`application/json`, requerido)

| Campo | Tipo | Requerido | Notas |
| --- | --- | --- | --- |
| `productId` | string | sí |  |
| `count` | integer | sí |  |

**Respuestas**

- `201` — sin esquema declarado

#### GET `/v1/admin/tenants/{tenantId}/devices`

- **operationId:** `AdminController_devices`
- **Autenticación:** cabecera `X-Admin-Key`

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `tenantId` | path | string | sí |

**Respuestas**

- `200` — sin esquema declarado

### account

#### POST `/v1/account/register`

- **operationId:** `AccountController_register`
- **Autenticación:** ninguna

**Respuestas**

- `201` — sin esquema declarado

#### POST `/v1/account/login`

- **operationId:** `AccountController_login`
- **Autenticación:** ninguna

**Respuestas**

- `200` — sin esquema declarado

#### POST `/v1/account/reset`

- **operationId:** `AccountController_reset`
- **Autenticación:** ninguna

**Respuestas**

- `204` — sin esquema declarado

#### GET `/v1/account/me`

- **operationId:** `AccountController_me`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Respuestas**

- `200` — sin esquema declarado

#### GET `/v1/account/tenants`

- **operationId:** `AccountController_tenants`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Respuestas**

- `200` — sin esquema declarado

#### POST `/v1/account/tenants`

- **operationId:** `AccountController_createTenant`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Respuestas**

- `201` — sin esquema declarado

#### GET `/v1/account/tenants/{tenantId}/invites`

- **operationId:** `AccountController_invites`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `tenantId` | path | string | sí |

**Respuestas**

- `200` — sin esquema declarado

#### POST `/v1/account/tenants/{tenantId}/invites`

- **operationId:** `AccountController_invite`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `tenantId` | path | string | sí |

**Respuestas**

- `201` — sin esquema declarado

#### POST `/v1/account/tenants/{tenantId}/virtual-device`

- **operationId:** `AccountController_virtualDevice`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `tenantId` | path | string | sí |

**Respuestas**

- `201` — sin esquema declarado

#### GET `/v1/account/devices`

- **operationId:** `AccountController_devices`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Respuestas**

- `200` — sin esquema declarado

#### GET `/v1/account/pets`

- **operationId:** `AccountController_pets`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Respuestas**

- `200` — sin esquema declarado

#### PATCH `/v1/account/pets`

- **operationId:** `AccountController_savePet`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Respuestas**

- `200` — sin esquema declarado

### webhooks

#### GET `/v1/webhooks`

- **operationId:** `WebhooksController_list`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Respuestas**

- `200` — sin esquema declarado

#### POST `/v1/webhooks`

- **operationId:** `WebhooksController_create`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Cuerpo** (`application/json`, requerido)

| Campo | Tipo | Requerido | Notas |
| --- | --- | --- | --- |
| `url` | string | sí |  |

**Respuestas**

- `201` — sin esquema declarado

#### DELETE `/v1/webhooks/{webhookId}`

- **operationId:** `WebhooksController_remove`
- **Autenticación:** `Authorization: Bearer <token>` (JWT)

**Parámetros**

| Nombre | En | Tipo | Requerido |
| --- | --- | --- | --- |
| `webhookId` | path | string | sí |

**Respuestas**

- `204` — sin esquema declarado

---

## Anexos: archivos del perfil BLE

Descargas enlazadas desde la página *Perfil BLE v1*.

### ble_profile.h

Fuente: <https://iotplatform.ovenbirdconsulting.com.ar/descargas/ble_profile.h>

```c
/* Perfil Ovenbird BLE v1 — referencia para el firmware de la unidad (ob.lora.unit).
 * Multibyte little-endian. Los vectores viven en docs/ble-test-vectors.json.
 */
#pragma once
#include <stdint.h>

#define OB_PRODUCT_ID "ob.lora.unit"
#define OB_PROTO_VERSION 1

/* 6f76656e-6269-7264-0001-000000000000 */
#define OB_UUID_SERVICE  0x6f,0x76,0x65,0x6e,0x62,0x69,0x72,0x64,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00
#define OB_UUID_PRODUCT  0x6f,0x76,0x65,0x6e,0x62,0x69,0x72,0x64,0x00,0x02,0x00,0x00,0x00,0x00,0x00,0x00
#define OB_UUID_UID      0x6f,0x76,0x65,0x6e,0x62,0x69,0x72,0x64,0x00,0x03,0x00,0x00,0x00,0x00,0x00,0x00
#define OB_UUID_PROTO    0x6f,0x76,0x65,0x6e,0x62,0x69,0x72,0x64,0x00,0x04,0x00,0x00,0x00,0x00,0x00,0x00
#define OB_UUID_FW       0x6f,0x76,0x65,0x6e,0x62,0x69,0x72,0x64,0x00,0x05,0x00,0x00,0x00,0x00,0x00,0x00
#define OB_UUID_LOCATION 0x6f,0x76,0x65,0x6e,0x62,0x69,0x72,0x64,0x00,0x10,0x00,0x00,0x00,0x00,0x00,0x00
#define OB_UUID_STATUS   0x6f,0x76,0x65,0x6e,0x62,0x69,0x72,0x64,0x00,0x11,0x00,0x00,0x00,0x00,0x00,0x00
#define OB_UUID_COMMAND  0x6f,0x76,0x65,0x6e,0x62,0x69,0x72,0x64,0x00,0x20,0x00,0x00,0x00,0x00,0x00,0x00
#define OB_UUID_ACK      0x6f,0x76,0x65,0x6e,0x62,0x69,0x72,0x64,0x00,0x21,0x00,0x00,0x00,0x00,0x00,0x00

#define OB_OPCODE_FIND_ME 1
#define OB_OPCODE_SET_INTERVAL 2

typedef struct __attribute__((packed)) {
  int32_t lat_e7;
  int32_t lon_e7;
  uint16_t hdop_x100; /* 0xFFFF = desconocido */
  uint8_t fix;        /* 0, 2 o 3 */
  uint8_t reserved;
  uint32_t ts;
} ob_location_t;

typedef struct __attribute__((packed)) {
  uint8_t battery_pct; /* 255 = desconocido */
  int8_t link_rssi_dbm;
  int8_t link_snr_db;
  uint8_t flags; /* bit 0 = collar_online */
  uint16_t seq;
  uint16_t age_s;
} ob_status_t;

typedef struct __attribute__((packed)) {
  uint16_t cmd_id;
  uint8_t opcode;
  uint16_t arg;
} ob_command_t;

typedef struct __attribute__((packed)) {
  uint16_t cmd_id;
  uint8_t result; /* 0 ok, 1 ocupado, 2 no soportado, 3 sin respuesta */
} ob_ack_t;
```

### ble-test-vectors.json

Fuente: <https://iotplatform.ovenbirdconsulting.com.ar/descargas/ble-test-vectors.json>

```json
{
  "version": 1,
  "note": "Little-endian. Hex exactamente como en docs/02-perfil-ble.md.",
  "cases": [
    {
      "id": "location-valid",
      "characteristic": "LOCATION",
      "hex": "28 d2 58 e9 30 b2 b3 dd 78 00 03 00 e0 b5 2f 67",
      "fields": {
        "lat": -38.0055,
        "lon": -57.5426,
        "hdop": 1.2,
        "fix": 3,
        "ts": 1731180000
      }
    },
    {
      "id": "location-no-fix",
      "characteristic": "LOCATION",
      "hex": "00 00 00 00 00 00 00 00 ff ff 00 00 00 00 00 00",
      "fields": {
        "lat": 0,
        "lon": 0,
        "hdop": null,
        "fix": 0,
        "ts": 0
      }
    },
    {
      "id": "status-normal",
      "characteristic": "STATUS",
      "hex": "57 a4 07 01 29 00 03 00",
      "fields": {
        "battery_pct": 87,
        "link_rssi_dbm": -92,
        "link_snr_db": 7,
        "collar_online": true,
        "seq": 41,
        "age_s": 3
      }
    },
    {
      "id": "status-extreme",
      "characteristic": "STATUS",
      "hex": "ff 88 fb 00 ff ff ff ff",
      "fields": {
        "battery_pct": null,
        "link_rssi_dbm": -120,
        "link_snr_db": -5,
        "collar_online": false,
        "seq": 65535,
        "age_s": 65535
      }
    },
    {
      "id": "command-find-me",
      "characteristic": "COMMAND",
      "hex": "07 00 01 0a 00",
      "fields": {
        "cmd_id": 7,
        "opcode": 1,
        "arg": 10
      }
    },
    {
      "id": "command-ack-ok",
      "characteristic": "COMMAND_ACK",
      "hex": "07 00 00",
      "fields": {
        "cmd_id": 7,
        "result": 0
      }
    }
  ]
}
```
