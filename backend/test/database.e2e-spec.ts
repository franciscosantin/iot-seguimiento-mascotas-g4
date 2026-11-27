import type { INestApplication } from '@nestjs/common';
import type { App } from 'supertest/types.js';
import { PrismaService } from '../src/database/prisma.service.js';
import { isUniqueViolation } from '../src/database/unique-violation.error.js';
import { createTestApp, resetDatabase } from './helpers/create-test-app.js';

// Prueba el esquema contra PostgreSQL real. Es el único test que usa
// PrismaService directamente: no hay un repositorio de por medio.
describe('Esquema de base de datos', () => {
  let app: INestApplication<App>;
  let prisma: PrismaService;

  const newUser = (email = 'ana@example.com') =>
    prisma.user.create({
      data: { email, passwordHash: 'hash', name: 'Ana' },
    });

  const newPet = (userId: string, deviceId: string | null = null) =>
    prisma.pet.create({
      data: { userId, name: 'Michi', species: 'cat', deviceId },
    });

  beforeAll(async () => {
    app = await createTestApp();
    prisma = app.get(PrismaService);
  });

  beforeEach(async () => {
    await resetDatabase(app);
  });

  afterAll(async () => {
    await app.close();
  });

  it('genera id UUID y fechas al crear un usuario', async () => {
    const user = await newUser();

    expect(user.id).toMatch(/^[0-9a-f-]{36}$/);
    expect(user.createdAt).toBeInstanceOf(Date);
    expect(user.updatedAt).toBeInstanceOf(Date);
    expect(user.phone).toBeNull();
  });

  it('rechaza un email repetido como violación de unicidad', async () => {
    await newUser();

    const error = await newUser().catch((e: unknown) => e);

    expect(isUniqueViolation(error)).toBe(true);
  });

  it('permite varias mascotas sin dispositivo', async () => {
    const user = await newUser();

    await newPet(user.id);
    await newPet(user.id);

    expect(await prisma.pet.count()).toBe(2);
  });

  it('rechaza el mismo deviceId en dos mascotas como violación de unicidad', async () => {
    const user = await newUser();
    await newPet(user.id, 'dev-1');

    const error = await newPet(user.id, 'dev-1').catch((e: unknown) => e);

    expect(isUniqueViolation(error)).toBe(true);
  });

  it('al borrar un usuario borra sus mascotas y códigos de emparejamiento', async () => {
    const user = await newUser();
    await newPet(user.id);
    await prisma.pairingCode.create({
      data: { userId: user.id, code: 'ABC123', expiresAt: new Date() },
    });

    await prisma.user.delete({ where: { id: user.id } });

    expect(await prisma.pet.count()).toBe(0);
    expect(await prisma.pairingCode.count()).toBe(0);
  });

  it('al borrar una mascota borra sus comandos find_me', async () => {
    const user = await newUser();
    const pet = await newPet(user.id, 'dev-1');
    await prisma.findMeCommand.create({
      data: {
        commandId: 'cmd-1',
        petId: pet.id,
        deviceId: 'dev-1',
        durationS: 10,
        expiresAt: new Date(),
      },
    });

    await prisma.pet.delete({ where: { id: pet.id } });

    expect(await prisma.findMeCommand.count()).toBe(0);
  });

  it('rechaza durationS fuera de 0..60 (CHECK), y no es una violación de unicidad', async () => {
    const user = await newUser();
    const pet = await newPet(user.id, 'dev-1');

    const error = await prisma.findMeCommand
      .create({
        data: {
          commandId: 'cmd-1',
          petId: pet.id,
          deviceId: 'dev-1',
          durationS: 61,
          expiresAt: new Date(),
        },
      })
      .catch((e: unknown) => e);

    expect(error).toBeInstanceOf(Error);
    expect(isUniqueViolation(error)).toBe(false);
    expect(await prisma.findMeCommand.count()).toBe(0);
  });

  it('actualiza updatedAt al modificar', async () => {
    const pet = await newPet((await newUser()).id);
    await new Promise((resolve) => setTimeout(resolve, 10));

    const updated = await prisma.pet.update({
      where: { id: pet.id },
      data: { name: 'Michi II' },
    });

    expect(updated.updatedAt.getTime()).toBeGreaterThan(
      pet.updatedAt.getTime(),
    );
    expect(updated.createdAt).toEqual(pet.createdAt);
  });
});
