import assert from "node:assert/strict";
import test from "node:test";
import { supportsFindMe } from "@/lib/domain/find-me-capability";
import { FakeAuthRepository } from "@/lib/infrastructure/fake/repositories/fake-auth.repository";
import { FakeCapabilitiesRepository } from "@/lib/infrastructure/fake/repositories/fake-capabilities.repository";
import { FakeDeviceRepository } from "@/lib/infrastructure/fake/repositories/fake-device.repository";
import { FakeEmbedTokenRepository } from "@/lib/infrastructure/fake/repositories/fake-embed-token.repository";
import { FakePetRepository } from "@/lib/infrastructure/fake/repositories/fake-pet.repository";
import { createAuthUseCases } from "@/lib/domain/use-cases/auth";
import { createCapabilitiesUseCases } from "@/lib/domain/use-cases/capabilities";
import { createDeviceUseCases } from "@/lib/domain/use-cases/devices";
import { createEmbedTokenUseCases } from "@/lib/domain/use-cases/embed-token";
import { createPetUseCases } from "@/lib/domain/use-cases/pets";
import { registerSchema } from "@/lib/presentation/validation/auth";

test("registration requires a matching password confirmation", () => {
  const values = {
    name: "Ana",
    email: "ana@example.com",
    password: "secreto123",
    confirmPassword: "otro-secreto",
    phone: "",
  };
  const result = registerSchema.safeParse(values);
  assert.equal(result.success, false);
  if (!result.success) {
    assert.equal(
      result.error.issues.find((issue) => issue.path[0] === "confirmPassword")?.message,
      "Las contraseñas no coinciden",
    );
  }
  assert.equal(registerSchema.safeParse({ ...values, confirmPassword: values.password }).success, true);
});

test("critical flow: login → pets → pairing → map → variant gate", async () => {
  const auth = createAuthUseCases(new FakeAuthRepository());
  const session = await auth.login({ email: "demo@example.com", password: "secret" });
  assert.equal(session.tokenType, "Bearer");
  assert.equal((await auth.me()).id, session.user?.id);

  const pets = createPetUseCases(new FakePetRepository());
  const firstPage = await pets.list({ page: 1, limit: 1 });
  assert.equal(firstPage.data.length, 1);
  assert.equal(firstPage.meta.total, 2);
  const created = await pets.create({ name: "Mapa", species: "dog", birthDate: "2021-02-01" });
  assert.equal((await pets.get(created.id)).name, created.name);
  assert.equal(created.birthDate?.toISOString().slice(0, 10), "2021-02-01");

  const devices = createDeviceUseCases(new FakeDeviceRepository());
  const code = await devices.createCode("collar de prueba");
  assert.equal(code.code.length, 6);
  assert.ok(code.expiresAt.getTime() > Date.now());
  const discoverable = await devices.list();
  assert.ok(discoverable.data.some((device) => device.deviceId === "fake-device-2"));
  const linked = await devices.link("fake-pet-2", "fake-device-2");
  assert.equal(linked.deviceId, "fake-device-2");
  assert.equal((await pets.get("fake-pet-2")).deviceId, "fake-device-2");

  const embedToken = await createEmbedTokenUseCases(new FakeEmbedTokenRepository()).get();
  assert.equal(embedToken.token, "fake-embed-token");
  assert.ok(embedToken.expiresAt.getTime() > Date.now());

  const capabilities = await createCapabilitiesUseCases(new FakeCapabilitiesRepository()).get();
  assert.equal(supportsFindMe(capabilities), true);
  assert.equal(supportsFindMe({ apiVersion: capabilities.apiVersion, variants: [] }), false);
});
