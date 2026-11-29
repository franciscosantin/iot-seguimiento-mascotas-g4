import assert from "node:assert/strict";
import test from "node:test";
import { AppError, type AppErrorKind } from "@/lib/domain/entities";
import {
  commandDetailMessage,
  deviceStatusErrorMessage,
  errorMessage,
} from "@/lib/presentation/error-message";

const allKinds: AppErrorKind[] = [
  "unauthorized",
  "forbidden",
  "not-found",
  "pet-not-found",
  "command-not-found",
  "device-not-found",
  "pet-without-device",
  "device-already-linked",
  "pet-already-has-device",
  "pairing-code-expired",
  "invalid-credentials",
  "email-already-registered",
  "invalid-input",
  "invalid-response",
  "conflict",
  "no-linked-devices",
  "rate-limited",
  "upstream-unavailable",
  "unexpected",
];

test("every AppError kind has generic user-facing copy", () => {
  for (const kind of allKinds) {
    const copy = errorMessage(new AppError(kind));
    assert.ok(copy.length > 0, `missing copy for ${kind}`);
    assert.ok(!copy.includes(kind), `semantic kind leaked for ${kind}`);
    assert.ok(!/\d{3}/.test(copy), `status code leaked for ${kind}`);
  }
});

test("unknown values never surface raw details", () => {
  const fallback = errorMessage(new AppError("unexpected"));
  const upstreamCopy = errorMessage(new AppError("upstream-unavailable"));

  assert.equal(errorMessage(new Error("token=secret@example.com")), fallback);
  assert.equal(errorMessage("Ovenbird 403: token expirado"), fallback);
  assert.equal(deviceStatusErrorMessage(new Error("stream 403")), upstreamCopy);
  assert.equal(deviceStatusErrorMessage(null), fallback);
});

test("only known command details become user copy", () => {
  const expected: Record<string, string> = {
    no_response: "El collar no respondió a tiempo.",
    busy: "El collar estaba ocupado. Volvé a intentarlo.",
    unsupported: "Este collar no admite esa duración.",
    invalid_param: "La duración solicitada no es válida.",
  };

  for (const [detail, copy] of Object.entries(expected)) {
    assert.equal(commandDetailMessage(detail), copy);
  }

  assert.equal(commandDetailMessage(null), null);
  assert.equal(commandDetailMessage("internal_error_code_42"), null);
});
