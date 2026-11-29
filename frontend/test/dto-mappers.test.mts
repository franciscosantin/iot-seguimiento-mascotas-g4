import assert from "node:assert/strict";
import test from "node:test";
import {
  commandStatusDtoSchema,
  findMeCommandDtoSchema,
  petDtoSchema,
  problemDtoSchema,
} from "@/lib/infrastructure/http/dto";
import { AppError } from "@/lib/domain/entities";
import { commandDetailMessage } from "@/lib/presentation/error-message";
import { formatBirthDate } from "@/lib/presentation/pet-labels";
import { toAppError, toCommandStatus, toFindMeCommand, toPet } from "@/lib/infrastructure/http/mappers";

const problem = {
  type: "about:blank",
  title: "Not Found",
  status: 404,
  detail: "internal detail must not reach the UI",
  code: "PET_NOT_FOUND",
};

test("problem DTO matches the agreed RFC 9457 contract", () => {
  assert.equal(problemDtoSchema.safeParse(problem).success, true);
  assert.equal(problemDtoSchema.safeParse({ ...problem, code: undefined }).success, false);
});

test("toAppError prefers semantic codes and falls back to safe status mapping", () => {
  assert.equal(toAppError(problem, 500).kind, "pet-not-found");
  assert.equal(toAppError({ ...problem, code: "UNKNOWN_CODE", status: 429 }, 404).kind, "rate-limited");
  assert.equal(toAppError({ ...problem, code: "UNKNOWN_CODE", status: 500 }, 500).kind, "unexpected");
  assert.equal(toAppError({ unexpected: true }, 403).kind, "forbidden");

  const error = toAppError(problem, 404);
  assert.ok(error instanceof AppError);
  assert.ok(!error.message.includes(problem.detail));
});

test("birth dates survive the wire round-trip as calendar dates", () => {
  const dto = petDtoSchema.parse({
    id: "pet-1",
    name: "Fido",
    species: "dog",
    breed: null,
    birthDate: "2021-02-01",
    photoUrl: null,
    deviceId: null,
    createdAt: "2021-02-01T00:00:00+00:00",
    updatedAt: "2021-02-01T00:00:00+00:00",
  });

  const pet = toPet(dto);
  assert.equal(pet.birthDate?.toISOString(), "2021-02-01T00:00:00.000Z");
  assert.equal(formatBirthDate(pet.birthDate), "01/02/2021");
});

test("FindMe entities keep only the agreed wire fields", () => {
  const commandDto = findMeCommandDtoSchema.parse({
    commandId: "command-1",
    petId: "pet-1",
    deviceId: "device-1",
    durationS: 10,
    status: "acked",
    createdAt: "2021-02-01T00:00:00+00:00",
    expiresAt: "2021-02-01T00:01:00+00:00",
  });
  const command = toFindMeCommand(commandDto);
  assert.equal(command.status, "acked");
  assert.equal(command.durationS, 10);
  assert.equal(command.commandId, "command-1");

  const statusDto = commandStatusDtoSchema.parse({
    ...commandDto,
    status: "failed",
    detail: "no_response",
    updatedAt: "2021-02-01T00:00:30+00:00",
  });
  const status = toCommandStatus(statusDto);
  assert.equal(status.status, "failed");
  assert.equal(status.detail, "no_response");
  assert.equal(commandDetailMessage(status.detail), "El collar no respondió a tiempo.");
});
