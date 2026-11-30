import { defineConfig, devices } from "@playwright/test";
import path from "node:path";
import { fileURLToPath } from "node:url";

const root = path.dirname(fileURLToPath(import.meta.url));
const backendPort = 3101;
const ovenbirdPort = 4101;
const frontendPort = 3100;
const testDatabaseUrl = "postgresql://pets:pets@127.0.0.1:5433/pets_test";

export default defineConfig({
  testDir: path.join(root, "e2e"),
  testMatch: "*.spec.mjs",
  timeout: 90_000,
  expect: { timeout: 20_000 },
  fullyParallel: false,
  workers: 1,
  reporter: [["list"]],
  use: {
    baseURL: `http://127.0.0.1:${frontendPort}`,
    timezoneId: "America/Argentina/Buenos_Aires",
    trace: "retain-on-failure",
  },
  projects: [{ name: "chromium", use: { ...devices["Desktop Chrome"] } }],
  webServer: [
    {
      name: "backend-test",
      command: "node backend/test/e2e-bridge-server.mjs",
      url: `http://127.0.0.1:${backendPort}/api/v1/capabilities`,
      env: {
        NODE_ENV: "test",
        PORT: String(backendPort),
        DATABASE_URL: testDatabaseUrl,
        JWT_SECRET: "e2e-only-secret-0123456789-abcdef",
        OVENBIRD_URL: `http://127.0.0.1:${ovenbirdPort}`,
        OVENBIRD_CLIENT_ID: "e2e-client",
        OVENBIRD_CLIENT_SECRET: "e2e-client-secret",
        OVENBIRD_FAKE_PORT: String(ovenbirdPort),
      },
      reuseExistingServer: false,
      timeout: 90_000,
    },
    {
      name: "frontend",
      command: `npm --prefix frontend run start -- --hostname 127.0.0.1 --port ${frontendPort}`,
      url: `http://127.0.0.1:${frontendPort}`,
      env: {
        NEXT_DIST_DIR: ".next-e2e",
        NEXT_PUBLIC_API_URL: `http://127.0.0.1:${backendPort}/api/v1`,
        BACKEND_URL: `http://127.0.0.1:${backendPort}/api/v1`,
        NEXT_PUBLIC_DATA_MODE: "http",
        NEXT_PUBLIC_OVENBIRD_URL: `http://127.0.0.1:${ovenbirdPort}`,
      },
      reuseExistingServer: false,
      timeout: 120_000,
    },
  ],
});
