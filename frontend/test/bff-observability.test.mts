import assert from "node:assert/strict";
import test from "node:test";
import {
  logBffEvent,
  logServerError,
  resolveRequestId,
  routeLabel,
  withRequestId,
  type BffLogEvent,
  type ServerErrorEvent,
} from "@/lib/infrastructure/next/observability";

function capture() {
  const lines: string[] = [];
  return {
    lines,
    sink: (line: string) => {
      lines.push(line);
    },
  };
}

test("resolveRequestId validates incoming ids and generates a safe fallback", () => {
  const incoming = "abc-123.XYZ_9";
  assert.equal(resolveRequestId(incoming), incoming);
  assert.equal(resolveRequestId([incoming, "second"]), incoming);

  for (const bad of ["Bearer secret", "a".repeat(65), "id with spaces", ""]) {
    const generated = resolveRequestId(bad);
    assert.match(generated, /^[A-Za-z0-9._-]{1,64}$/);
    assert.notEqual(generated, bad);
  }
});

test("routeLabel never exposes dynamic segments", () => {
  assert.equal(routeLabel(["pets", "pet-123", "find-me"]), "pets");
  assert.equal(routeLabel(["auth", "login"]), "auth");
  assert.equal(routeLabel(["pets/secret@example.com?token=abc"]), "other");
  assert.equal(routeLabel([]), "other");
});

test("BFF logs only allowlisted fields", () => {
  const { lines, sink } = capture();
  const event = {
    level: "error",
    requestId: "req-1",
    method: "POST",
    route: "pets",
    status: 502,
    code: "BACKEND_UNAVAILABLE",
    upstreamStatus: 503,
    detail: "Bearer secret@example.com",
    authorization: "Bearer secret@example.com",
  } as BffLogEvent;

  logBffEvent(event, sink);

  assert.equal(lines.length, 1);
  const line = lines[0];
  const record = JSON.parse(line);
  assert.deepEqual(Object.keys(record).sort(), [
    "code",
    "level",
    "method",
    "requestId",
    "route",
    "service",
    "status",
    "ts",
    "upstreamStatus",
  ]);
  assert.equal(record.code, "BACKEND_UNAVAILABLE");
  assert.equal(record.upstreamStatus, 503);
  assert.ok(!line.includes("Bearer"));
  assert.ok(!line.includes("secret@example.com"));
});

test("server error logs omit request headers, path and error message", () => {
  const { lines, sink } = capture();
  const event = {
    requestId: "req-2",
    method: "GET",
    route: "/app/dashboard/page.tsx",
    routeType: "render",
    errorName: "TypeError",
    digest: "digest-1",
    path: "/pets/a@b.com?token=xyz",
    headers: { cookie: "session=secret" },
    message: "secret@example.com",
  } as ServerErrorEvent;

  logServerError(event, sink);

  assert.equal(lines.length, 1);
  const line = lines[0];
  const record = JSON.parse(line);
  assert.deepEqual(Object.keys(record).sort(), [
    "digest",
    "errorName",
    "level",
    "method",
    "requestId",
    "route",
    "routeType",
    "service",
    "ts",
  ]);
  assert.ok(!line.includes("token=xyz"));
  assert.ok(!line.includes("session=secret"));
  assert.ok(!line.includes("secret@example.com"));
});

test("withRequestId echoes the id and preserves response metadata", async () => {
  const response = withRequestId(
    new Response("problem", {
      status: 502,
      headers: { "Content-Type": "application/problem+json" },
    }),
    "req-3",
  );

  assert.equal(response.headers.get("x-request-id"), "req-3");
  assert.equal(response.headers.get("content-type"), "application/problem+json");
  assert.equal(response.status, 502);
  assert.equal(await response.text(), "problem");
});
