# Plan 4 — Native firmware harness + cloud bridge pipeline

Working checklist for the end-to-end test plan based on native firmware logic and the simulated Ovenbird Cloud bridge.

## Locked assumptions

- **One native process** with two independent `RadioSim` instances, reusing `firmware/dispositivo1/test/test_e2e_unit`.
- **In-memory `FakeHttp` first**; no sockets, secrets, or real Ovenbird calls in the early steps.
- The shared runner lives in a new `firmware/native-e2e/` directory.
- Production firmware paths stay untouched unless a real defect is found.
- Backend and frontend are joined only after the firmware chain is stable.

## Boundary map

| Boundary | Implementation |
| --- | --- |
| Collar ↔ Unit | Two `RadioSim` instances with explicit frame carrying |
| Unit ↔ Cloud bridge | Shared `BleSim` used by both `Unit` and `CloudBridge` |
| Cloud bridge ↔ Cloud | `IHttp`; first `FakeCloud`, later an optional real-cloud adapter |

## Steps

- [x] **1. Baseline and boundary map**
  - **Change:** no code. Confirm `make -C firmware/dispositivo1 test` and `make -C firmware/dispositivo2 test` pass.
  - **Verify:** dispositivo2 passes 24 suites; dispositivo1 passes all pure suites plus the 15-test cross-suite. The full `make test` in dispositivo1 is still blocked by a pre-existing missing PlatformIO dependency: `build/check_main` needs `TinyGPS++.h` and `pio` is not installed here. The Windows `test.ps1` already skips that target when the dependency is absent. Not changed in this plan.

- [x] **2. Add harness-owned native world**
  - **Change:** added `firmware/native-e2e/world.{h,cpp}` as the harness's own copy of the collar + unit + two `RadioSim` + `BleSim` glue. `firmware/dispositivo1/` and `firmware/dispositivo2/` remain untouched: the original 15-test cross-suite stays intact as a regression oracle. The duplication is deliberate — the harness world must grow to include the cloud bridge, `FakeCloud` and evidence output without dragging the legacy suite along. Methods return `bool` instead of calling Unity, so the runner has no dependency on the test shim's per-translation-unit state.
  - **Verify:** the untouched `test_e2e_unit` still passes all 15 tests and all 6 pure dispositivo1 suites pass; `native-e2e/world.cpp` compiles standalone with the same protocol include paths and ASan/UBSan flags.

- [x] **3. Add smoke runner**
  - **Change:** added `firmware/native-e2e/main.cpp` with `--scenario smoke`, plus the harness `Makefile` (ASan/UBSan) and `.gitignore`. It boots collar + unit, runs 1 second of simulated time, issues a short `find_me` to exercise the BLE ACK path, and prints one consistent set of facts: fix, coordinates, battery, online state, ACK id/result and collar command count. No Unity and no dependency on the legacy suites.
  - **Verify:** `make -C firmware/native-e2e test` exits 0 with `SMOKE OK` and `dev_id=0x0401`; two consecutive runs produce byte-identical output; an unknown scenario exits 2.

- [x] **4. Attach CloudBridge**
  - **Change:** added harness-owned `fake_http.h` (`FakeHttp` + `FakeOut`, no URL, token or sockets). `World` now ticks an optional non-owning `CloudBridge*` after the unit and radio carry, so collar → radio → unit → bridge run in one loop. New `--scenario cloud_bridge_smoke` enables the bridge over the same `BleSim` used by `Unit` and runs 100 ms of simulated time.
  - **Verify:** output shows `bridge.enabled=1`, exactly one `POST /v1/ingest` (plus one command poll), `reports_ok=1`, `http_failures=0` and the bridge log line. Two runs are byte-identical. No network or credentials involved; `firmware/dispositivo1/` and `firmware/dispositivo2/` remain untouched.

- [x] **5. Telemetry uplink scenario**
  - **Change:** added `--scenario telemetry_uplink` (25 s simulated, stepped 10 ms at a time so the fake can stamp each call). `FakeHttp` records per-call `at_ms` and HTTP status. The scenario checks `location`, `battery_pct`, `collar_online`, `fw_version`, `seq` and `ts` in every body, strictly increasing `seq`, at least 1 s between ingests, and all responses `200`.
  - **Verify:** 4 ingests at 10 / 9140 / 19140 / 20240 ms with `seq` 1762776000…1762776003 and identical field sets; two runs are byte-identical. Evidence lines list path, simulated time, status, `seq`, `ts` and fields; no token exists anywhere in the fake.

- [x] **6. Find-me ACK scenario**
  - **Change:** added `--scenario find_me_acked` with a three-response script (ingest `{}`, poll `{"id":"cmd-7","dps":{"find_me":10}}`, ack `{}`, then the default `{}`). It checks the BLE command, LoRa execution, active buzzer, real BLE ACK from the unit and the single confirmation POST.
  - **Verify:** `cmds_executed=1`, `ble.ack_notifies=1`, collar still sounding, `cmds_acked=1`, `ack.path=/v1/bridge/commands/cmd-7/ack`, `ack.body={"result":"ok"}`, `ack.status=200`. `cmds_when_ack_posted=1` proves no optimistic `ok` was sent before the collar ACK. Two runs are byte-identical.

- [x] **7. Failure and idempotency scenarios**
  - **Change:** added `find_me_no_ack`, `find_me_retry`, `find_me_stop` and `unsupported_cloud_command`, plus a shared `CloudRig` that stamps fake HTTP calls with simulated time. With the radio link cut, the unit retries and then reports `sin respuesta del collar`; when the link returns, the collar executes once despite four accepted LoRa TX attempts. A stop command cancels the buzzer and both commands are acknowledged. An unsupported DPS is rejected without any LoRa send.
  - **Verify:** all four named scenarios pass with `srand(2024)`, are byte-identical across two runs each, and run under ASan/UBSan via `make test`. Evidence includes exact ACK paths/bodies, `radio_tx_ok=4` for the retry, `commands_repeated=0`, and `cmds_executed=0` for the unsupported command.

- [x] **8. Contract-checking FakeCloud**
  - **Change:** replaced `fake_http.h` and its scripted response list with harness-owned `fake_cloud.h`. `FakeCloud` validates method, exact path and body for `/v1/ingest`, `/v1/bridge/commands?wait=0` and `/v1/bridge/commands/{id}/ack`, serves only queued commands, and records call times, statuses and violations. Scenarios now enqueue just the command payloads; any violation increments a global counter that fails the whole run. `--inject-bad-request` is a manual negative control, not part of `make test`.
  - **Verify:** all eight scenarios pass under ASan/UBSan and two full `make test` runs are byte-identical. The negative control emits `CONTRACT VIOLATION call=0 detail=path desconocido` and exits 1 with `1 VIOLACIONES DE CONTRATO`, even though the bridge retries and finishes the scenario. No token, URL or socket is involved; `firmware/dispositivo1/` and `firmware/dispositivo2/` remain untouched.

- [x] **9. Evidence output**
  - **Change:** added `--evidence <dir>`; it creates the directory if needed and writes one compact `<scenario>.json` per run. Each record has scenario, result, simulated time, frame counters (radio TX/rx/rejected and BLE ACKs), final collar state and counters, cloud counters, contract violations, and every HTTP call with method, path, simulated `at_ms`, status and escaped body. Scenario functions capture the snapshot before their local objects go out of scope; HTTP timestamps are now stamped in the bridge/find-me scenarios too.
  - **Verify:** all eight files parse as JSON, and two full runs into different directories are byte-identical (`diff -r` clean). The negative control writes `result:"fail"` with `contract_violations:1` and the malformed `/v1/ingest?malformed=1` call at status 400, then exits 1. No wall-clock time or output path is written into the evidence.

- [x] **10. Make/CI target**
  - **Change:** `make -C firmware/native-e2e test` already builds with `-fsanitize=address,undefined` and runs all eight scenarios; added a final `@printf 'TODOS LOS TESTS OK\n'`. Because each scenario is its own recipe line, any failure aborts the target before the marker. Windows `test.ps1` remains deferred as optional.
  - **Verify:** from the repo root the command prints eight `scenario=` blocks, all eight `... OK` lines, then `TODOS LOS TESTS OK`. No network, credentials or platform services are required.

- [x] **11. Join backend and frontend locally**
  - **Change:** added `npm run test:e2e`, which prepares the test DB, rebuilds backend and frontend into an isolated `.next-e2e` directory, regenerates deterministic native evidence, and runs Playwright. A test-only Nest server overrides `OvenbirdService`; a local Ovenbird embed mock serves devices, status, history and SSE from that evidence. The browser uses the real same-origin BFF with an httpOnly session cookie and the real `@ovenbird/react` SDK in `http` mode.
  - **Verify:** `npm run test:e2e` passes twice consecutively. It asserts the Leaflet marker, `En línea`, `77%`, find-me `pending → acked`, the session cookie flags, and zero direct browser calls to the backend port. No backend production code was changed.
  - **Stop condition:** satisfied — SDK injection was already possible through the Nest Testing override, so no production change was needed.

- [x] **12. Real cloud smoke and docs**
  - **Change:** `firmware/native-e2e/real_cloud.h` is a thin libcurl `IHttp` adapter; URL and token come from `IOT_E2E_CLOUD_URL` / `IOT_E2E_BRIDGE_TOKEN` at runtime. `e2e/real-cloud.mjs` mints a disposable bridge token with the credentials already in `backend/.env` (`/v1/auth/token` → `/v1/pairing/codes` → `/v1/app/pair`), runs `cloud_bridge_smoke` and `telemetry_uplink` unchanged, verifies cloud history against the native evidence, and deletes the paired device in `finally`. `--unix-time` keeps reports inside the cloud retention window; the adapter paces ingests at 1.1 s because the platform enforces 1 report/s. The token is never printed, passed as an argument, or written to disk.
  - **Verify:** `npm run test:real-cloud` ends with `REAL CLOUD SMOKE OK`; all ingests return HTTP 200; cloud history `battery_pct=77` and `location=-34.603722,-58.381592 fix=3d` match the evidence; device cleanup returns 204. Only ingest and command polling are covered against the real cloud: command ACKs remain exercised by `FakeCloud` because command IDs are platform-generated. No BLE app, no real LoRa RF, no ESP32 WiFi/TLS glue.
  - **Stop condition:** satisfied for the documented scope; the root README records the command and the limits.

## Recommended order

Start with **step 2**, then **step 3**. Those are the foundation; steps 4–8 then become small additive scenarios rather than a large rewrite.

## Scope limits

This plan intentionally does **not** claim to test:

- the closed Ovenbird Smart app;
- real BLE or LoRa RF;
- the unvalidated ESP32 WiFi/HTTPS glue in `firmware/dispositivo2/src/cloud_http_esp32.cpp`;
- any behavior that requires real credentials committed to the repository.
