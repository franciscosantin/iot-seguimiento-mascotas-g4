// Smoke real contra Ovenbird Cloud: el token NO se guarda ni se pasa por argumentos.
// Se crea con un emparejamiento descartable, vive solo en el entorno del proceso nativo y el
// dispositivo se borra al final. Sin Wokwi, sin BLE y sin RF real.
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const root = fileURLToPath(new URL("..", import.meta.url));
const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

function credentials() {
  const file = path.join(root, "backend", ".env");
  const local = {};
  if (fs.existsSync(file)) {
    for (const line of fs.readFileSync(file, "utf8").split(/\r?\n/)) {
      const m = line.match(/^([A-Z0-9_]+)=(.*)$/);
      if (m) local[m[1]] = m[2].trim().replace(/^["']|["']$/g, "");
    }
  }
  const values = {
    url: process.env.OVENBIRD_URL ?? local.OVENBIRD_URL,
    clientId: process.env.OVENBIRD_CLIENT_ID ?? local.OVENBIRD_CLIENT_ID,
    clientSecret: process.env.OVENBIRD_CLIENT_SECRET ?? local.OVENBIRD_CLIENT_SECRET,
  };
  for (const [key, value] of Object.entries(values)) {
    if (!value) throw new Error(`falta la credencial ${key} para el smoke real`);
  }
  return values;
}

async function api(base, method, endpoint, body, token) {
  const response = await fetch(base + endpoint, {
    method,
    headers: {
      "content-type": "application/json",
      ...(token ? { authorization: `Bearer ${token}` } : {}),
    },
    ...(body ? { body: JSON.stringify(body) } : {}),
  });
  const text = await response.text();
  let json = null;
  try { json = JSON.parse(text); } catch { /* cuerpo vacio */ }
  return { status: response.status, json, text };
}

function runNative(binary, scenario, unixTime, evidenceDir, cloudUrl, bridgeToken) {
  const child = spawnSync(binary,
    ["--scenario", scenario, "--unix-time", String(unixTime), "--evidence", evidenceDir],
    { cwd: root, encoding: "utf8", env: { ...process.env, IOT_E2E_CLOUD_URL: cloudUrl, IOT_E2E_BRIDGE_TOKEN: bridgeToken } });
  // Defensa en profundidad: si el adaptador imprimiera el secreto, el smoke falla sin revelarlo.
  assert.ok(!child.stdout.includes(bridgeToken) && !child.stderr.includes(bridgeToken),
    `el token aparecio en la salida de ${scenario}`);
  if (child.stdout) process.stdout.write(child.stdout);
  if (child.stderr) process.stderr.write(child.stderr);
  assert.equal(child.status, 0, `fallo el escenario real ${scenario}`);
}

function checkEvidence(record) {
  assert.equal(record.result, "ok", `evidencia ${record.scenario}: resultado`);
  assert.equal(record.contract_violations, 0, `evidencia ${record.scenario}: contrato`);
  const ingests = record.http.filter((c) => c.path === "/v1/ingest");
  assert.ok(ingests.length >= 1, `evidencia ${record.scenario}: sin ingests`);
  for (const call of record.http) assert.equal(call.status, 200, `evidencia ${record.scenario}: HTTP ${call.status}`);
  assert.equal(record.cloud.reports_ok, ingests.length, `evidencia ${record.scenario}: reportes aceptados`);
  return ingests;
}

async function main() {
  const { url, clientId, clientSecret } = credentials();
  const base = url.replace(/\/$/, "");
  const suffix = Date.now().toString(16).toUpperCase();
  const label = `native-e2e-${suffix}`;
  let accessToken;
  let deviceId;

  try {
    const auth = await api(base, "POST", "/v1/auth/token", {
      clientId, clientSecret, grantType: "client_credentials",
    });
    assert.equal(auth.status, 200, "autenticacion contra la nube");
    accessToken = auth.json.accessToken;
    assert.ok(accessToken, "accessToken ausente");

    const code = await api(base, "POST", "/v1/pairing/codes", { label }, accessToken);
    assert.equal(code.status, 201, "creacion del codigo de emparejamiento");
    assert.ok(code.json.code, "codigo de emparejamiento ausente");

    const pair = await api(base, "POST", "/v1/app/pair", {
      code: code.json.code, productId: "ob.lora.unit", uid: `E2E${suffix}`, name: label,
    });
    assert.equal(pair.status, 200, "emparejamiento");
    const bridgeToken = pair.json.bridgeToken;
    deviceId = pair.json.deviceId;
    assert.ok(bridgeToken && deviceId, "respuesta de emparejamiento incompleta");
    const cloudUrl = String(pair.json.apiBaseUrl ?? base).replace(/\/$/, "");

    const build = spawnSync("make", ["-C", path.join(root, "firmware/native-e2e"), "build/native-e2e-real"],
      { cwd: root, encoding: "utf8" });
    if (build.status !== 0) process.stderr.write(build.stdout + build.stderr);
    assert.equal(build.status, 0, "compilacion del adaptador real");

    const unixTime = Math.floor(Date.now() / 1000);
    const evidenceDir = path.join(root, "e2e", ".evidence", `real-cloud-${suffix}`);
    const binary = path.join(root, "firmware/native-e2e/build/native-e2e-real");
    for (const [index, scenario] of ["cloud_bridge_smoke", "telemetry_uplink"].entries()) {
      if (index > 0) await sleep(1200);  // la nube admite 1 reporte/s por dispositivo
      runNative(binary, scenario, unixTime, evidenceDir, cloudUrl, bridgeToken);
    }

    const telemetry = JSON.parse(fs.readFileSync(path.join(evidenceDir, "telemetry_uplink.json"), "utf8"));
    const ingests = checkEvidence(telemetry);
    checkEvidence(JSON.parse(fs.readFileSync(path.join(evidenceDir, "cloud_bridge_smoke.json"), "utf8")));
    const report = JSON.parse(ingests[0].body).reports[0];
    const expected = { battery: report.dps.battery_pct, location: report.dps.location };

    const from = new Date((unixTime - 3600) * 1000).toISOString();
    const to = new Date((unixTime + 300) * 1000).toISOString();
    const history = async (dp) => {
      const res = await api(base, "GET", `/v1/devices/${deviceId}/history?dp=${dp}&from=${from}&to=${to}`, null, accessToken);
      assert.equal(res.status, 200, `historia ${dp}`);
      assert.ok(res.json.items.length > 0, `historia ${dp} vacia`);
      return res.json.items[res.json.items.length - 1].value;
    };
    const battery = await history("battery_pct");
    const location = await history("location");
    assert.equal(battery, expected.battery, "bateria en la historia de la nube");
    assert.ok(Math.abs(location.lat - expected.location.lat) < 0.000001, "latitud en la nube");
    assert.ok(Math.abs(location.lon - expected.location.lon) < 0.000001, "longitud en la nube");
    assert.equal(location.fix, expected.location.fix, "fix en la nube");
    console.log(`historia.battery_pct=${battery}`);
    console.log(`historia.location=${location.lat},${location.lon} fix=${location.fix}`);
    console.log(`evidencia=e2e/.evidence/real-cloud-${suffix}`);
    console.log("REAL CLOUD SMOKE OK");
  } finally {
    if (deviceId && accessToken) {
      const removed = await api(base, "DELETE", `/v1/devices/${deviceId}`, null, accessToken);
      assert.equal(removed.status, 204, "borrado del dispositivo de prueba");
      console.log("dispositivo de prueba eliminado");
    }
  }
}

main().catch((error) => {
  console.error(`REAL CLOUD SMOKE FAIL: ${error.message}`);
  process.exitCode = 1;
});
