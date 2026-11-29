import assert from "node:assert/strict";
import test from "node:test";
import { deviceStatusErrorMessage } from "@/lib/presentation/error-message";

const expected =
  "No pudimos completar la solicitud. Intentá de nuevo en unos instantes.";

test("device status errors show mapped copy, never SDK details", () => {
  const sdkErrors = [
    new Error("Ovenbird 403"),
    new Error("stream 401"),
    new Error("Failed to fetch"),
    "Ovenbird 500: token expirado",
  ];

  for (const error of sdkErrors) {
    const copy = deviceStatusErrorMessage(error);
    const detail = error instanceof Error ? error.message : String(error);

    assert.equal(copy, expected);
    assert.ok(!copy.includes(detail), `raw SDK detail leaked: ${detail}`);
    assert.ok(!/\d{3}/.test(copy));
  }
});
