import { readFileSync } from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const here = path.dirname(fileURLToPath(import.meta.url));

export const EVIDENCE_DIR = path.join(here, ".evidence");
export const SCENARIO = "find_me_acked";

export function loadEvidence() {
  const file = path.join(EVIDENCE_DIR, `${SCENARIO}.json`);
  const evidence = JSON.parse(readFileSync(file, "utf8"));
  const runtime = JSON.parse(
    readFileSync(path.join(EVIDENCE_DIR, "runtime.json"), "utf8"),
  );

  if (evidence.result !== "ok" || evidence.contract_violations !== 0) {
    throw new Error(`native evidence is not ok: ${file}`);
  }

  const ingest = evidence.http.find(
    (call) => call.method === "POST" && call.path === "/v1/ingest",
  );
  const ack = evidence.http.find(
    (call) => call.method === "POST" && call.path.endsWith("/ack"),
  );
  if (!ingest || !ack || ack.status !== 200 || ack.body !== '{"result":"ok"}') {
    throw new Error(`native evidence has no successful ACK: ${file}`);
  }

  const nativeCommandId = ack.path.split("/").at(-2);
  if (!runtime.commandId.startsWith(nativeCommandId)) {
    throw new Error(`runtime command is not derived from native evidence: ${file}`);
  }

  const report = JSON.parse(ingest.body).reports[0];
  if (!report) throw new Error(`native evidence has no telemetry report: ${file}`);

  return {
    commandId: runtime.commandId,
    deviceId: runtime.deviceId,
    deviceName: "Collar nativo",
    location: report.dps.location,
    batteryPct: report.dps.battery_pct,
    lastSeenAt: new Date(report.ts * 1000).toISOString(),
    ackAtMs: ack.at_ms,
    scenario: evidence.scenario,
  };
}
