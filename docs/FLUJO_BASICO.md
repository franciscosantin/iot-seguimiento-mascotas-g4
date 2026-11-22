# Flujo básico del sistema — IoT Seguimiento de Mascotas

Resumen del flujo punta a punta según la consigna (`TP FINAL CONSIGNA v1.4.md`) y el diagrama de arquitectura de clase.

## 1. Arquitectura y flujo general

```text
[ GATO ]
   |
   v
+---------------+   LoRa 433 MHz   +---------------+    BLE     +--------------------+
|    Disp 1     | <==============> |    Disp 2     | <========> | Celular            |
| Collar (Nano) |  (o RadioSim)    | Unidad (ESP32)| (Perfil v1)| Ovenbird Smart (*) |
| GPS + LoRa    |                  | LoRa + BLE    |            +--------------------+
+---------------+                  +---------------+                      ^
        \_______________   _______________/                               | HTTPS
                         v                                                v
                  [ INTERFAZ 1 ]                                +--------------------+
           (Trama acordada entre grupos)                        | Ovenbird IoT   (*) |
                                                                | Cloud              |
                                                                +--------------------+
                                                                     ^          ^
                                                     @ovenbird/node  |          | @ovenbird/react
                                                     (clientSecret)  |          | (embed token)
                                                                     v          |
                             +---------------+   API REST    +---------------+  |
                             |     Front     | <===========> |     Back      |  |
                             |    Next.js    |   (Swagger)   |    NestJS     |  |
                             +---------------+               +---------------+  |
                               |     \______________   ______________/          |
                               |                     v                          |
                               |              [ INTERFAZ 2 ]                    |
                               |        (API acordada entre grupos)             |
                               +------------------------------------------------+
                                         (Mapa y estado en vivo vía SDK)

(*) Provisto por la cátedra.
```

---

## 2. Componentes y responsabilidades

| Componente | Responsable | Rol principal |
| --- | --- | --- |
| **Disp 1 — Collar** (`Arduino Nano + GPS + LoRa`) | Grupo | Obtiene ubicación (GPS real o NMEA simulado), la envía periódicamente por LoRa y ejecuta comandos (buzzer/LED, intervalo). |
| **Disp 2 — Unidad** (`ESP32 + LoRa + BLE`) | Grupo | Recibe tramas del collar, valida/descarta datos inválidos y expone datos, comandos y confirmaciones por BLE según el perfil v1. |
| **App Ovenbird Smart** | Cátedra | Se conecta a la unidad por BLE, vincula el dispositivo con código y sincroniza datos/comandos con la nube por HTTPS. |
| **Ovenbird IoT Cloud** | Cátedra | Nube IoT compartida (multi-tenant): almacena estado/telemetría, gestiona eventos en tiempo real, emparejamiento y tokens. |
| **Back** (`NestJS`) | Grupo | Administra usuarios, mascotas y vínculos con dispositivos; habla con la nube solo vía `@ovenbird/node` (guarda `clientSecret`) y emite tokens cortos al front. |
| **Front** (`Next.js`) | Grupo | Portal web del usuario: login, CRUD de mascotas, vinculación y mapa/estado en vivo embebidos con `@ovenbird/react` (sin conocer secretos). |

---

## 3. Flujos básicos

### A. Telemetría (Collar → Nube → Usuario)
1. **Disp 1 (Collar)** lee posición GPS (real o simulada) y arma una trama con secuencia/integridad.
2. Envía la trama por **LoRa** (`INTERFAZ 1`) a **Disp 2 (Unidad)**.
3. **Disp 2** valida la trama (descarta corruptas o duplicadas) y actualiza sus características **BLE**.
4. **App Ovenbird Smart** recibe los datos por BLE y los envía por **HTTPS** a **Ovenbird IoT Cloud**.
5. **Front** muestra ubicación y estado en vivo (online, batería, última vez visto) usando `@ovenbird/react` con un token corto pedido al **Back**.

### B. Comandos (Usuario / Nube → Collar)
1. Un comando (ej. sonar aviso o cambiar intervalo de reporte) baja desde **Ovenbird IoT Cloud** → **App Ovenbird Smart** → **Disp 2** (BLE).
2. **Disp 2** reenvía el comando al **Disp 1** por **LoRa** (`INTERFAZ 1`).
3. **Disp 1** ejecuta la acción (buzzer/LED o cambio de configuración) y devuelve confirmación por el camino inverso hasta la nube.

### C. Vinculación de dispositivo y acceso web
1. Usuario inicia sesión en **Front** → **Back** (`INTERFAZ 2`).
2. Para vincular una mascota, **Back** solicita un código a la nube (`ob.pairing.createCode`) y **Front** se lo muestra al usuario.
3. El usuario ingresa ese código en **Ovenbird Smart** junto a la unidad BLE; la unidad queda registrada en el tenant del grupo.
4. **Back** lista los dispositivos del tenant y asocia el elegido a la mascota en su base de datos.
5. Al abrir el mapa, **Front** pide un token de embebido al **Back** (`ob.embed.createToken` filtrado a los dispositivos del usuario) y el SDK `@ovenbird/react` consulta **Ovenbird IoT Cloud** directamente.

---

## 4. Interfaces entre grupos (interoperabilidad)

- **`INTERFAZ 1` (Collar ↔ Unidad):** protocolo/trama LoRa acordado entre todos los grupos. Cualquier collar debe funcionar con cualquier unidad.
- **`INTERFAZ 2` (Front ↔ Back):** API REST acordada y documentada en Swagger. Cualquier frontend debe funcionar con cualquier backend.
- **Extensibilidad:** los campos propios de cada variante deben poder ser ignorados por componentes que no los conozcan, y las tramas inválidas/incompletas se descartan sin romper el flujo.

> **Variante Grupo 4 — Buscar y guiar:** sobre este flujo base, permitir hacer sonar el collar con confirmación de recepción y mostrar claramente en la unidad el estado del collar y qué tan reciente es su última posición.
