import assert from "node:assert/strict";
import test from "node:test";
import { AppError } from "@/lib/domain/entities";
import { FakeDeviceRepository } from "@/lib/infrastructure/fake/repositories/fake-device.repository";
import { FakeFindMeRepository } from "@/lib/infrastructure/fake/repositories/fake-find-me.repository";
import { fakeDevices, fakePets } from "@/lib/infrastructure/fake/fake-store";

test("a fake FindMe command targets a linked fixture device", async () => {
  const pet = fakePets.find((candidate) => candidate.deviceId);
  assert.ok(pet, "fixture without a linked collar");

  const findMe = new FakeFindMeRepository();
  const command = await findMe.send(pet.id, 10);

  assert.equal(command.deviceId, pet.deviceId);
  assert.ok(
    fakeDevices.some((device) => device.deviceId === command.deviceId),
    `command targets unknown fixture device: ${command.deviceId}`,
  );

  const pending = await findMe.status(pet.id, command.commandId);
  assert.equal(pending.deviceId, command.deviceId);
  assert.equal(pending.status, "pending");

  const acked = await findMe.status(pet.id, command.commandId);
  assert.equal(acked.deviceId, command.deviceId);
  assert.equal(acked.status, "acked");
});

test("a fake FindMe command follows the backend PET_WITHOUT_DEVICE contract", async () => {
  const pet = fakePets.find((candidate) => !candidate.deviceId);
  assert.ok(pet, "fixture without an unlinked pet");

  const findMe = new FakeFindMeRepository();

  await assert.rejects(
    () => findMe.send(pet.id, 10),
    (error: unknown) => error instanceof AppError && error.kind === "pet-without-device",
  );
  await assert.rejects(
    () => findMe.send("fake-pet-missing", 10),
    (error: unknown) => error instanceof AppError && error.kind === "pet-not-found",
  );
});

test("a pairing code exposes exactly one free fixture device", async () => {
  const devices = new FakeDeviceRepository();
  const code = await devices.createCode();

  assert.match(code.code, /^\d{6}$/);
  assert.ok(code.expiresAt.getTime() > Date.now());

  const visible = await devices.list();
  const free = visible.data.filter((device) => device.petId === null);

  assert.deepEqual(
    free.map((device) => device.deviceId),
    ["fake-device-2"],
  );
  assert.ok(
    free.every((device) => fakeDevices.some((fixture) => fixture.deviceId === device.deviceId)),
  );
});
