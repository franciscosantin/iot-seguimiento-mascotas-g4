import assert from "node:assert/strict";
import test from "node:test";
import { capabilitiesDtoSchema, emptyResponseSchema } from "@/lib/infrastructure/http/dto";
import { AppError } from "@/lib/domain/entities";
import { apiFetch } from "@/lib/infrastructure/http/http-client";

interface FetchCall {
  url: string;
  init?: RequestInit;
}

function problem(code: string, status: number): Response {
  return Response.json(
    {
      type: "about:blank",
      title: "Error",
      status,
      detail: "internal detail must not reach the UI",
      code,
    },
    { status, headers: { "Content-Type": "application/problem+json" } },
  );
}

async function withFetch(
  response: Response,
  run: (calls: FetchCall[]) => Promise<void>,
): Promise<void> {
  const originalFetch = globalThis.fetch;
  const calls: FetchCall[] = [];
  globalThis.fetch = (async (input: RequestInfo | URL, init?: RequestInit) => {
    calls.push({ url: String(input), init });
    return response;
  }) as typeof fetch;

  try {
    await run(calls);
  } finally {
    globalThis.fetch = originalFetch;
  }
}

test("apiFetch talks only to the same-origin BFF with no token header", async () => {
  const payload = { apiVersion: "1", variants: ["find-and-guide"] };
  await withFetch(Response.json(payload), async (calls) => {
    const result = await apiFetch("/capabilities", capabilitiesDtoSchema);

    assert.deepEqual(result, payload);
    assert.equal(calls[0].url, "/api/v1/capabilities");
    const headers = calls[0].init?.headers as Record<string, string>;
    assert.equal(headers["Content-Type"], "application/json");
    assert.equal("Authorization" in headers, false);
    assert.equal(calls[0].init?.cache, "no-store");
  });
});

test("apiFetch accepts a 204 empty response", async () => {
  await withFetch(new Response(null, { status: 204 }), async (calls) => {
    const result = await apiFetch("/auth/logout", emptyResponseSchema, { method: "POST" });

    assert.equal(result, undefined);
    assert.equal(calls[0].init?.method, "POST");
  });
});

test("apiFetch maps problem responses to semantic app errors", async () => {
  await withFetch(problem("UNAUTHORIZED", 401), async () => {
    await assert.rejects(
      () => apiFetch("/auth/me", capabilitiesDtoSchema),
      (error: unknown) => error instanceof AppError && error.kind === "unauthorized",
    );
  });

  await withFetch(problem("PET_NOT_FOUND", 404), async () => {
    await assert.rejects(
      () => apiFetch("/pets/missing", capabilitiesDtoSchema),
      (error: unknown) => error instanceof AppError && error.kind === "pet-not-found",
    );
  });
});

test("apiFetch rejects a wrong response shape as invalid-response", async () => {
  await withFetch(Response.json({ unexpected: true }), async () => {
    await assert.rejects(
      () => apiFetch("/capabilities", capabilitiesDtoSchema),
      (error: unknown) => error instanceof AppError && error.kind === "invalid-response",
    );
  });
});
