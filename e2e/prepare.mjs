import { execFileSync } from "node:child_process";
import { mkdirSync, writeFileSync } from "node:fs";
import net from "node:net";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { EVIDENCE_DIR, SCENARIO } from "./evidence.mjs";

const root = path.dirname(path.dirname(fileURLToPath(import.meta.url)));
const testDatabaseUrl = "postgresql://pets:pets@127.0.0.1:5433/pets_test";
const frontendEnv = {
  ...process.env,
  NEXT_DIST_DIR: ".next-e2e",
  NEXT_PUBLIC_API_URL: "http://127.0.0.1:3101/api/v1",
  BACKEND_URL: "http://127.0.0.1:3101/api/v1",
  NEXT_PUBLIC_DATA_MODE: "http",
  NEXT_PUBLIC_OVENBIRD_URL: "http://127.0.0.1:4101",
};

function run(command, args, env = process.env) {
  execFileSync(command, args, { cwd: root, env, stdio: "inherit" });
}

function waitForTcp(host, port, timeoutMs = 30000) {
  return new Promise((resolve, reject) => {
    const deadline = Date.now() + timeoutMs;
    const attempt = () => {
      const socket = net.connect(port, host);
      socket.once("connect", () => {
        socket.destroy();
        resolve();
      });
      socket.once("error", () => {
        socket.destroy();
        if (Date.now() >= deadline) {
          reject(new Error(`timeout waiting for ${host}:${port}`));
          return;
        }
        setTimeout(attempt, 500);
      });
    };
    attempt();
  });
}

run("docker", ["compose", "-f", "backend/docker-compose.yml", "up", "-d", "db-test"]);
await waitForTcp("127.0.0.1", 5433);

run("npm", ["--prefix", "backend", "run", "build"]);
execFileSync("npm", ["exec", "--", "prisma", "migrate", "deploy"], {
  cwd: path.join(root, "backend"),
  env: { ...process.env, DATABASE_URL: testDatabaseUrl },
  stdio: "inherit",
});

// The pairing flow uses a fixed test code and a single simulated collar.
run("docker", [
  "compose",
  "-f",
  "backend/docker-compose.yml",
  "exec",
  "-T",
  "db-test",
  "psql",
  "-U",
  "pets",
  "-d",
  "pets_test",
  "-c",
  "TRUNCATE pairing_codes; UPDATE pets SET device_id = NULL;",
]);

run("make", ["-C", "firmware/native-e2e", "build/native-e2e"]);
mkdirSync(EVIDENCE_DIR, { recursive: true });
run("firmware/native-e2e/build/native-e2e", [
  "--scenario",
  SCENARIO,
  "--evidence",
  EVIDENCE_DIR,
]);
const runId = Date.now();
writeFileSync(
  path.join(EVIDENCE_DIR, "runtime.json"),
  `${JSON.stringify({
    deviceId: `dev-native-collar-${runId}`,
    commandId: `cmd-7-${runId}`,
  })}\n`,
);
run("npm", ["--prefix", "frontend", "run", "build"], frontendEnv);

console.log(`E2E PREPARATION OK scenario=${SCENARIO}`);
