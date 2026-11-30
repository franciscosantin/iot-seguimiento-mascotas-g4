import http from "node:http";
import { Test } from "@nestjs/testing";
import { OvenbirdService } from "@ovenbird/node/nest";
import { AppModule } from "../dist/app.module.js";
import { setupApp } from "../dist/common/setup-app.js";
import { loadEvidence } from "../../e2e/evidence.mjs";

const evidence = loadEvidence();
const deviceId = evidence.deviceId;
const commandId = evidence.commandId;
const backendPort = Number(process.env.PORT ?? 3101);
const ovenbirdPort = Number(process.env.OVENBIRD_FAKE_PORT ?? 4101);

const device = {
  deviceId,
  productId: "ob.lora.unit",
  uid: "NATIVE000001",
  name: evidence.deviceName,
  online: true,
  lastSeenAt: new Date(evidence.lastSeenAt),
  createdAt: new Date(evidence.lastSeenAt),
  metadata: {},
  connection: "ble-bridge",
};

const statusBody = {
  deviceId,
  online: true,
  lastSeenAt: evidence.lastSeenAt,
  dps: {
    location: { value: evidence.location, ts: evidence.lastSeenAt },
    battery_pct: { value: evidence.batteryPct, ts: evidence.lastSeenAt },
  },
};

let commandStatus = "pending";

function notFound() {
  const error = new Error("not found in fake Ovenbird");
  error.name = "OvenbirdNotFoundError";
  error.status = 404;
  error.code = "not_found";
  return error;
}

function buildCommand() {
  return {
    commandId,
    deviceId,
    dps: { find_me: 10 },
    status: commandStatus,
    createdAt: new Date(evidence.lastSeenAt),
    updatedAt: new Date(),
    expiresAt: new Date(Date.now() + 330_000),
  };
}

function embedToken() {
  const payload = Buffer.from(
    JSON.stringify({ sub: "e2e-embed", exp: Math.floor(Date.now() / 1000) + 3600 }),
  ).toString("base64url");
  return `e2e.${payload}.signature`;
}

const ovenbirdMock = {
  pairing: {
    createCode: async () => ({
      code: "E2E0001",
      expiresAt: new Date(Date.now() + 600_000),
    }),
  },
  devices: {
    list: async () => ({ items: [{ ...device, createdAt: new Date() }] }),
    get: async (requestedId) => {
      if (requestedId !== deviceId) throw notFound();
      return device;
    },
  },
  embed: {
    createToken: async () => ({
      token: embedToken(),
      expiresAt: new Date(Date.now() + 3_600_000),
    }),
  },
  commands: {
    send: async (requestedId) => {
      if (requestedId !== deviceId) throw notFound();
      commandStatus = "pending";
      return buildCommand();
    },
    get: async (requestedId) => {
      if (requestedId !== commandId) throw notFound();
      return buildCommand();
    },
  },
};

function setCors(res) {
  res.setHeader("Access-Control-Allow-Origin", "*");
  res.setHeader(
    "Access-Control-Allow-Headers",
    "authorization, content-type, last-event-id",
  );
  res.setHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
}

function sendJson(res, status, body) {
  res.writeHead(status, {
    "Content-Type": "application/json",
    "Cache-Control": "no-store",
  });
  res.end(JSON.stringify(body));
}

function handleStream(req, res) {
  res.writeHead(200, {
    "Content-Type": "text/event-stream",
    "Cache-Control": "no-cache",
    Connection: "keep-alive",
  });
  res.write(
    `event: device.online\ndata: ${JSON.stringify({ deviceId, ts: evidence.lastSeenAt })}\n\n`,
  );
  res.write(
    `event: device.report\ndata: ${JSON.stringify({
      deviceId,
      ts: evidence.lastSeenAt,
      dps: {
        location: evidence.location,
        battery_pct: evidence.batteryPct,
      },
    })}\n\n`,
  );
  const keepAlive = setInterval(() => res.write(": keepalive\n\n"), 5000);
  req.on("close", () => clearInterval(keepAlive));
}

const ovenbirdFake = http.createServer((req, res) => {
  setCors(res);
  if (req.method === "OPTIONS") {
    res.writeHead(204);
    res.end();
    return;
  }

  const url = new URL(req.url ?? "/", `http://127.0.0.1:${ovenbirdPort}`);

  // Test-only control: the native ACK record decides when the cloud reports acked.
  if (
    req.method === "POST" &&
    url.pathname === `/__test/commands/${commandId}/ack`
  ) {
    commandStatus = "acked";
    sendJson(res, 200, {
      commandId,
      status: commandStatus,
      source: evidence.scenario,
      atMs: evidence.ackAtMs,
    });
    return;
  }

  if (!req.headers.authorization?.startsWith("Bearer ")) {
    sendJson(res, 401, { error: "unauthorized" });
    return;
  }

  if (url.pathname === "/v1/embed/devices") {
    sendJson(res, 200, { items: [device] });
    return;
  }

  const statusMatch = url.pathname.match(/^\/v1\/embed\/devices\/([^/]+)\/status$/);
  if (statusMatch) {
    if (statusMatch[1] !== deviceId) {
      sendJson(res, 404, { error: "not_found" });
      return;
    }
    sendJson(res, 200, statusBody);
    return;
  }

  const historyMatch = url.pathname.match(/^\/v1\/embed\/devices\/([^/]+)\/history$/);
  if (historyMatch) {
    if (historyMatch[1] !== deviceId) {
      sendJson(res, 404, { error: "not_found" });
      return;
    }
    sendJson(res, 200, {
      items: [{ ts: evidence.lastSeenAt, value: evidence.location }],
    });
    return;
  }

  if (url.pathname === "/v1/embed/stream") {
    if (url.searchParams.get("deviceId") !== deviceId) {
      sendJson(res, 404, { error: "not_found" });
      return;
    }
    handleStream(req, res);
    return;
  }

  sendJson(res, 404, { error: "not_found" });
});

const moduleRef = await Test.createTestingModule({ imports: [AppModule] })
  .overrideProvider(OvenbirdService)
  .useValue(ovenbirdMock)
  .compile();

const app = moduleRef.createNestApplication();
setupApp(app);

await new Promise((resolve, reject) => {
  ovenbirdFake.once("error", reject);
  ovenbirdFake.listen(ovenbirdPort, "127.0.0.1", resolve);
});
console.log(`E2E OVENBIRD FAKE listening on ${ovenbirdPort}`);

await app.listen(backendPort, "127.0.0.1");
console.log(`E2E BACKEND TEST listening on ${backendPort}`);

let shuttingDown = false;
async function shutdown() {
  if (shuttingDown) return;
  shuttingDown = true;
  await app.close();
  ovenbirdFake.close();
  process.exit(0);
}
process.on("SIGTERM", shutdown);
process.on("SIGINT", shutdown);
