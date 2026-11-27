import type { INestApplication } from '@nestjs/common';
import type { App } from 'supertest/types.js';
import { AppProblemException } from '../src/common/errors/app-problem.exception.js';
import { PrismaService } from '../src/database/prisma.service.js';
import { PetsService } from '../src/pets/pets.service.js';
import { createTestApp, resetDatabase } from './helpers/create-test-app.js';

// Contrato de PetsService para otros módulos, contra PostgreSQL real
// (service → repository → base). Los datos de prueba se crean con Prisma
// porque los endpoints de alta todavía no existen.
describe('Contrato de PetsService', () => {
  let app: INestApplication<App>;
  let prisma: PrismaService;
  let pets: PetsService;
  let ana: string;
  let beto: string;

  const newUser = async (email: string) =>
    (
      await prisma.user.create({
        data: { email, passwordHash: 'hash', name: email },
      })
    ).id;

  const newPet = async (userId: string, name = 'Michi') =>
    (await prisma.pet.create({ data: { userId, name, species: 'cat' } })).id;

  const expectProblem = async (
    promise: Promise<unknown>,
    status: number,
    code: string,
  ) => {
    const error = await promise.catch((e: unknown) => e);

    expect(error).toBeInstanceOf(AppProblemException);
    expect((error as AppProblemException).getStatus()).toBe(status);
    expect((error as AppProblemException).code).toBe(code);
  };

  beforeAll(async () => {
    app = await createTestApp();
    prisma = app.get(PrismaService);
    pets = app.get(PetsService);
  });

  beforeEach(async () => {
    await resetDatabase(app);
    ana = await newUser('ana@example.com');
    beto = await newUser('beto@example.com');
  });

  afterAll(async () => {
    await app.close();
  });

  describe('findOwnedPetOrThrow', () => {
    it('devuelve la mascota a su dueño', async () => {
      const petId = await newPet(ana);

      const pet = await pets.findOwnedPetOrThrow(ana, petId);

      expect(pet).toMatchObject({ id: petId, userId: ana, name: 'Michi' });
    });

    it('responde 404 PET_NOT_FOUND ante una mascota de otro usuario', async () => {
      const petId = await newPet(ana);

      await expectProblem(
        pets.findOwnedPetOrThrow(beto, petId),
        404,
        'PET_NOT_FOUND',
      );
    });

    it('responde 404 PET_NOT_FOUND ante una mascota inexistente', async () => {
      await expectProblem(
        pets.findOwnedPetOrThrow(ana, '00000000-0000-4000-8000-000000000000'),
        404,
        'PET_NOT_FOUND',
      );
    });

    it('responde 404 PET_NOT_FOUND (no 500) si petId no es un UUID', async () => {
      await expectProblem(
        pets.findOwnedPetOrThrow(ana, 'abc'),
        404,
        'PET_NOT_FOUND',
      );
    });
  });

  describe('setDevice', () => {
    it('vincula un dispositivo y devuelve el Pet de la API', async () => {
      const petId = await newPet(ana);

      const response = await pets.setDevice(ana, petId, 'dev-1');

      expect(response).toMatchObject({ id: petId, deviceId: 'dev-1' });
      expect(response).not.toHaveProperty('userId');
    });

    it('es idempotente con el mismo dispositivo', async () => {
      const petId = await newPet(ana);
      await pets.setDevice(ana, petId, 'dev-1');

      const response = await pets.setDevice(ana, petId, 'dev-1');

      expect(response.deviceId).toBe('dev-1');
    });

    it('responde 409 DEVICE_ALREADY_LINKED si el dispositivo es de otra mascota', async () => {
      await pets.setDevice(ana, await newPet(ana), 'dev-1');
      const otherPet = await newPet(beto);

      await expectProblem(
        pets.setDevice(beto, otherPet, 'dev-1'),
        409,
        'DEVICE_ALREADY_LINKED',
      );
    });

    it('desvincula con null y libera el dispositivo para otra mascota', async () => {
      const first = await newPet(ana);
      const second = await newPet(beto);
      await pets.setDevice(ana, first, 'dev-1');

      const unlinked = await pets.setDevice(ana, first, null);
      const relinked = await pets.setDevice(beto, second, 'dev-1');

      expect(unlinked.deviceId).toBeNull();
      expect(relinked.deviceId).toBe('dev-1');
    });

    it('responde 404 PET_NOT_FOUND y no vincula una mascota ajena', async () => {
      const petId = await newPet(ana);

      await expectProblem(
        pets.setDevice(beto, petId, 'dev-1'),
        404,
        'PET_NOT_FOUND',
      );
      expect(await pets.findByDeviceId('dev-1')).toBeNull();
    });
  });

  describe('consultas de dispositivos vinculados', () => {
    let linkedAna: string;
    let linkedBeto: string;

    beforeEach(async () => {
      linkedAna = await newPet(ana, 'Con collar');
      await newPet(ana, 'Sin collar');
      linkedBeto = await newPet(beto, 'De Beto');
      await pets.setDevice(ana, linkedAna, 'dev-ana');
      await pets.setDevice(beto, linkedBeto, 'dev-beto');
    });

    it('findByDeviceId encuentra la mascota vinculada', async () => {
      await expect(pets.findByDeviceId('dev-ana')).resolves.toMatchObject({
        id: linkedAna,
        userId: ana,
      });
    });

    it('findByDeviceId devuelve null para un dispositivo libre', async () => {
      await expect(pets.findByDeviceId('dev-libre')).resolves.toBeNull();
    });

    it('findLinkedPetsByUser devuelve solo las mascotas con collar del usuario', async () => {
      const linked = await pets.findLinkedPetsByUser(ana);

      expect(linked.map((pet) => pet.id)).toEqual([linkedAna]);
    });

    it('findAllLinkedDeviceMap incluye las mascotas con collar de todos los usuarios', async () => {
      const map = await pets.findAllLinkedDeviceMap();

      expect(map).toEqual(
        new Map([
          ['dev-ana', { petId: linkedAna, userId: ana }],
          ['dev-beto', { petId: linkedBeto, userId: beto }],
        ]),
      );
    });
  });
});
