# Extensiones de Interoperabilidad — Grupo 4 (*Buscar y guiar*)

**Complemento de:** `ESPECIFICACION_INTEROPERABILIDAD_COMPLETA.md`  
**Variante asignada:** `find-and-guide` (*Buscar y guiar*)  
**Alcance:** Exclusivamente las extensiones y consideraciones de interfaz propias del Grupo 4 en **Interfaz 1 (LoRa)**, **Interfaz 1b (BLE v1)** e **Interfaz 2 (REST `/api/v1`)**. Todo lo no mencionado aquí se rige sin cambios por la especificación común.

---

## Resumen

| Interfaz | ¿Requiere extensión de contrato? | Alcance Grupo 4 |
| --- | :---: | --- |
| **Interfaz 1: Collar ↔ Unidad (LoRa / `RadioSim`)** | **No** | Usa 100% la trama y comandos comunes (`TYPE 0x01`, `CMD 0x02 FIND_ME`, `ACK 0x03`). |
| **Interfaz 1b: Unidad ↔ Ovenbird Smart (BLE v1)** | **No** | El Perfil BLE v1 es cerrado; solo aplican consideraciones de mapeo y confirmación real de `find_me`. |
| **Interfaz 2: Backend ↔ Frontend (REST `/api/v1`)** | **Sí** | Anuncio de `find-and-guide` en `/capabilities` + **2 endpoints nuevos** para disparar y consultar `find_me`. |

---

## 1. Interfaz 1 — Collar ↔ Unidad (LoRa / `RadioSim`)

**No requiere extensiones.**

- No se agregan TLVs propios (`0x40–0x4F`) ni comandos propios (`0x40–0x4F`).
- La variante opera íntegramente sobre el protocolo común:
  - Telemetría `TYPE 0x01` (`FLAGS.FIX`, `FIX_AGE`, `BAT`, `SEQ`), con `FLAGS.ESCUCHA_CONTINUA = 1` y `FLAGS.MODO_AHORRO = 0` en el collar del Grupo 4.
  - Comando `0x02 FIND_ME` (`PLEN = 1`, `u8` `0–60` s; `0` = detener) y confirmación `TYPE 0x03 ACK` (`0x00 OK` al iniciar; si llega otro `FIND_ME` mientras suena, actualiza el tiempo restante y responde `0x00 OK`; `> 60` → `0x02 INVALID_PARAM`).

---

## 2. Interfaz 1b — Unidad ↔ Ovenbird Smart (BLE v1)

**No requiere extensiones de protocolo:** el servicio GATT `ob.lora.unit` y sus características/opcodes son cerrados por Ovenbird Cloud.

**Consideraciones de interfaz relevantes para la variante y el puente LoRa ↔ BLE:**

1. **Confirmación real en `COMMAND_ACK` (sin ACK optimista):** la Unidad **nunca** debe notificar `COMMAND_ACK (result = 0)` al recibir la escritura BLE en `COMMAND`. Debe responder `result = 0 (ok)` únicamente al recibir el `ACK (TYPE 0x03, RESULT = 0x00)` real del collar por LoRa.
2. **Mapeo de `COMMAND` BLE ↔ LoRa (opcodes invertidos e IDs distintos):**

   | BLE `opcode` (LE) | BLE `arg` (`uint16`) | LoRa `CMD_CODE` | LoRa `PARAMS` (BE) | Validación en Unidad |
   | --- | --- | --- | --- | --- |
   | `1` (`find_me`) | `0–60` s | `0x02` (`FIND_ME`) | `u8` (`1` byte) | Si `> 60` → responder BLE `result = 2`. |
   | `2` (`set_interval`) | `5–3600` s | `0x01` (`SET_INTERVAL`) | `u16` (`2` bytes) | Si `< 5` o `> 3600` → responder BLE `result = 2`. |
   | Cualquier otro | — | — | — | Responder BLE `result = 2` (`no soportado`). |

   - Correlacionar `ble_cmd_id (uint16 LE)` ↔ `lora_cmd_id (uint8)` para emitir `COMMAND_ACK` con el `cmd_id` BLE original.
3. **Mapeo de resultados a `COMMAND_ACK.result` (`uint8`):**
   - Collar `ACK 0x00 OK` → `0` (`ok`).
   - Cola de comandos llena → `1` (`ocupado`).
   - Collar `ACK 0x01 UNSUPPORTED` / `0x02 INVALID_PARAM` / `0x03 FAILED` o comando inválido → `2` (`no soportado`).
   - Timeout / sin respuesta del collar → `3` (`sin respuesta`). Si el collar interoperado anuncia `ESCUCHA_CONTINUA = 0` (ej. modo ahorro), el timeout debe abarcar la espera hasta la próxima ventana RX y no vencer a los pocos segundos.
4. **Frescura y conversiones en telemetría (`LOCATION` / `STATUS`):**
   - `STATUS.age_s`: informar `min(65535, FIX_AGE + segundos_desde_recepcion_lora)` (`65535` si nunca hubo fix).
   - Respetar las conversiones obligatorias de formato entre LoRa y BLE v1: **big-endian → little-endian**, `lat/lon × 10⁶ → × 10⁷` (`0` si `fix = 0`) y `FIX` `0/1/2 → 0/2/3`.

---

## 3. Interfaz 2 — Backend ↔ Frontend (REST `/api/v1`)

**Requiere extensión** bajo el mecanismo de variantes (`GET /api/v1/capabilities`).  
Las **14 rutas comunes** y los **modelos base** (`AuthToken`, `User`, `Pet`, `Device`) **no requieren cambios ni campos adicionales**.

### 3.1 Descubrimiento (`GET /api/v1/capabilities`)

El Backend del Grupo 4 anuncia únicamente su variante:

```json
{
  "apiVersion": "1",
  "variants": ["find-and-guide"]
}
```

Las rutas de esta extensión se etiquetan en Swagger (`/api/docs`) con `x-variant: "find-and-guide"`.

### 3.2 Endpoints propios (`x-variant: "find-and-guide"`)

| Método y ruta exacta | Auth | Request | Response | Errores esperados (RFC 9457) |
| --- | :---: | --- | --- | --- |
| `POST /api/v1/pets/{petId}/find-me` | Bearer | `{ durationS?: number }` *(entero `0–60`, default `10`; `0` = detener)* | `202 Accepted` (`FindMeCommand`) | `400`, `401`, `404 PET_NOT_FOUND`, `409 PET_WITHOUT_DEVICE`, `422`, `429`, `502`/`503` |
| `GET /api/v1/pets/{petId}/commands/{commandId}` | Bearer | — | `200 OK` (`CommandStatus`) | `401`, `404 PET_NOT_FOUND \| COMMAND_NOT_FOUND`, `429`, `502`/`503` |

### 3.3 Modelos de respuesta

```typescript
// FindMeCommand — Response 202 de POST /api/v1/pets/{petId}/find-me
{
  commandId: string;               // ID de comando devuelto por Ovenbird
  petId: string;
  deviceId: string;
  durationS: number;               // Entero 0..60
  status: "pending" | "acked";     // "pending" normalmente; "acked" si confirma en el acto (ej. dispositivo virtual)
  createdAt: string;               // ISO 8601 UTC
  expiresAt: string;               // ISO 8601 UTC
}

// CommandStatus — Response 200 de GET /api/v1/pets/{petId}/commands/{commandId}
{
  commandId: string;
  petId: string;
  deviceId: string;
  status: "pending" | "acked" | "failed" | "expired";
  detail: string | null;           // Motivo en caso de fallo (ej. "no_response", "busy", "unsupported", "invalid_param") o null
  updatedAt: string;               // ISO 8601 UTC
}
```

### 3.4 Reglas de contrato

1. **Aislamiento por usuario:** ambos endpoints validan pertenencia de `petId` al usuario autenticado (`404 PET_NOT_FOUND` si no existe o es ajeno). En `GET .../commands/{commandId}`, si `commandId` no existe o no corresponde al dispositivo de esa mascota, responde `404 COMMAND_NOT_FOUND`.
2. **Mascota sin collar:** `POST .../find-me` sobre una mascota con `deviceId == null` responde `409 PET_WITHOUT_DEVICE`.
3. **Semántica asíncrona (`202 Accepted`):** `POST .../find-me` envía el DP `find_me` vía `@ovenbird/node` (`ob.commands.send`) y responde sin bloquear esperando el ACK, con `ttlS` por defecto de `330 s` (configurable) para interoperar con collares en modo ahorro. El estado se consulta mediante `GET .../commands/{commandId}`.
4. **Errores y compatibilidad:** rigen el formato RFC 9457 y la traducción de errores de `@ovenbird/node` de la especificación común. Si un backend ajeno no declara `"find-and-guide"` en `/capabilities`, estas rutas no se invocan.
