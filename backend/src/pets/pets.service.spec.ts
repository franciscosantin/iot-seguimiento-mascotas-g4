import { jest } from '@jest/globals';
import { AppProblemException } from '../common/errors/app-problem.exception.js';
import { UniqueViolationError } from '../database/unique-violation.error.js';
import type { PetEntity } from './pet.entity.js';
import type { PetsRepository } from './pets.repository.js';
import { PetsService } from './pets.service.js';

function buildPet(overrides: Partial<PetEntity> = {}): PetEntity {
  return {
    id: 'pet-1',
    userId: 'user-1',
    name: 'Michi',
    species: 'cat',
    breed: null,
    birthDate: null,
    photoUrl: null,
    deviceId: null,
    createdAt: new Date('2026-11-23T10:00:00.000Z'),
    updatedAt: new Date('2026-11-23T10:00:00.000Z'),
    ...overrides,
  };
}

describe('PetsService', () => {
  const repository = {
    findOwned: jest.fn<PetsRepository['findOwned']>(),
    findByDeviceId: jest.fn<PetsRepository['findByDeviceId']>(),
    findLinkedByUser: jest.fn<PetsRepository['findLinkedByUser']>(),
    findAllLinked: jest.fn<PetsRepository['findAllLinked']>(),
    setDevice: jest.fn<PetsRepository['setDevice']>(),
    listByUser: jest.fn<PetsRepository['listByUser']>(),
    create: jest.fn<PetsRepository['create']>(),
    update: jest.fn<PetsRepository['update']>(),
    delete: jest.fn<PetsRepository['delete']>(),
  };
  const service = new PetsService(repository as unknown as PetsRepository);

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

  beforeEach(() => {
    jest.resetAllMocks();
  });

  describe('list', () => {
    it('pide al repositorio la página de las mascotas del usuario', async () => {
      repository.listByUser.mockResolvedValue({ items: [], total: 0 });

      await service.list('user-1', { page: 3, limit: 10 });

      expect(repository.listByUser).toHaveBeenCalledWith('user-1', 20, 10);
    });

    it('devuelve los Pet de la API y el meta de paginación', async () => {
      repository.listByUser.mockResolvedValue({
        items: [buildPet({ id: 'pet-1' }), buildPet({ id: 'pet-2' })],
        total: 12,
      });

      const page = await service.list('user-1', { page: 1, limit: 2 });

      expect(page.meta).toEqual({ page: 1, limit: 2, total: 12 });
      expect(page.data.map((pet) => pet.id)).toEqual(['pet-1', 'pet-2']);
      expect(page.data[0]).not.toHaveProperty('userId');
    });
  });

  describe('create', () => {
    it('crea la mascota para el usuario, con los opcionales ausentes en null', async () => {
      repository.create.mockResolvedValue(buildPet());

      const response = await service.create('user-1', {
        name: 'Michi',
        species: 'cat',
      });

      expect(repository.create).toHaveBeenCalledWith('user-1', {
        name: 'Michi',
        species: 'cat',
        breed: null,
        birthDate: null,
        photoUrl: null,
      });
      expect(response).toMatchObject({ id: 'pet-1', deviceId: null });
    });

    it.each([
      ['2020-05-17', '2020-05-17T00:00:00.000Z'],
      ['2020-05-17T23:30:00-03:00', '2020-05-17T00:00:00.000Z'],
      ['2020-05-17T01:00:00+09:00', '2020-05-17T00:00:00.000Z'],
    ])('guarda birthDate %s como el día escrito por el cliente', async (sent, stored) => {
      repository.create.mockResolvedValue(buildPet());

      await service.create('user-1', {
        name: 'Michi',
        species: 'cat',
        birthDate: sent,
      });

      expect(repository.create).toHaveBeenCalledWith(
        'user-1',
        expect.objectContaining({ birthDate: new Date(stored) }),
      );
    });
  });

  describe('getOne', () => {
    it('devuelve el Pet de la API', async () => {
      repository.findOwned.mockResolvedValue(buildPet());

      const response = await service.getOne('user-1', 'pet-1');

      expect(response.id).toBe('pet-1');
      expect(response).not.toHaveProperty('userId');
    });

    it('lanza 404 PET_NOT_FOUND si no es del usuario', async () => {
      repository.findOwned.mockResolvedValue(null);

      await expectProblem(
        service.getOne('user-2', 'pet-1'),
        404,
        'PET_NOT_FOUND',
      );
    });
  });

  describe('update', () => {
    it('pasa al repositorio solo los campos enviados', async () => {
      repository.update.mockResolvedValue(buildPet({ name: 'Michi II' }));

      const response = await service.update('user-1', 'pet-1', {
        name: 'Michi II',
      });

      expect(repository.update).toHaveBeenCalledWith('user-1', 'pet-1', {
        name: 'Michi II',
        species: undefined,
        breed: undefined,
        birthDate: undefined,
        photoUrl: undefined,
      });
      expect(response.name).toBe('Michi II');
    });

    it('borra un campo opcional cuando llega en null', async () => {
      repository.update.mockResolvedValue(buildPet());

      await service.update('user-1', 'pet-1', {
        breed: null,
        birthDate: null,
        photoUrl: null,
      });

      expect(repository.update).toHaveBeenCalledWith(
        'user-1',
        'pet-1',
        expect.objectContaining({
          breed: null,
          birthDate: null,
          photoUrl: null,
        }),
      );
    });

    it('ignora null en name y species, que son obligatorios', async () => {
      repository.update.mockResolvedValue(buildPet());

      await service.update('user-1', 'pet-1', {
        name: null,
        species: null,
      } as unknown as Parameters<typeof service.update>[2]);

      expect(repository.update).toHaveBeenCalledWith(
        'user-1',
        'pet-1',
        expect.objectContaining({ name: undefined, species: undefined }),
      );
    });

    it('lanza 404 PET_NOT_FOUND si el repositorio no modificó nada', async () => {
      repository.update.mockResolvedValue(null);

      await expectProblem(
        service.update('user-2', 'pet-1', { name: 'X' }),
        404,
        'PET_NOT_FOUND',
      );
    });
  });

  describe('remove', () => {
    it('borra la mascota del usuario', async () => {
      repository.delete.mockResolvedValue(true);

      await expect(service.remove('user-1', 'pet-1')).resolves.toBeUndefined();
      expect(repository.delete).toHaveBeenCalledWith('user-1', 'pet-1');
    });

    it('lanza 404 PET_NOT_FOUND si el repositorio no borró nada', async () => {
      repository.delete.mockResolvedValue(false);

      await expectProblem(
        service.remove('user-2', 'pet-1'),
        404,
        'PET_NOT_FOUND',
      );
    });
  });

  describe('findOwnedPetOrThrow', () => {
    it('devuelve la mascota del usuario', async () => {
      const pet = buildPet();
      repository.findOwned.mockResolvedValue(pet);

      await expect(service.findOwnedPetOrThrow('user-1', 'pet-1')).resolves.toBe(
        pet,
      );
      expect(repository.findOwned).toHaveBeenCalledWith('user-1', 'pet-1');
    });

    it('lanza 404 PET_NOT_FOUND si el repositorio no la encuentra', async () => {
      repository.findOwned.mockResolvedValue(null);

      await expectProblem(
        service.findOwnedPetOrThrow('user-1', 'pet-1'),
        404,
        'PET_NOT_FOUND',
      );
    });
  });

  describe('findByDeviceId', () => {
    it('devuelve la mascota vinculada a ese dispositivo', async () => {
      const pet = buildPet({ deviceId: 'dev-1' });
      repository.findByDeviceId.mockResolvedValue(pet);

      await expect(service.findByDeviceId('dev-1')).resolves.toBe(pet);
      expect(repository.findByDeviceId).toHaveBeenCalledWith('dev-1');
    });

    it('devuelve null si el dispositivo está libre', async () => {
      repository.findByDeviceId.mockResolvedValue(null);

      await expect(service.findByDeviceId('dev-1')).resolves.toBeNull();
    });
  });

  describe('findLinkedPetsByUser', () => {
    it('devuelve las mascotas con collar del usuario', async () => {
      const pets = [buildPet({ deviceId: 'dev-1' })];
      repository.findLinkedByUser.mockResolvedValue(pets);

      await expect(service.findLinkedPetsByUser('user-1')).resolves.toBe(pets);
      expect(repository.findLinkedByUser).toHaveBeenCalledWith('user-1');
    });
  });

  describe('findAllLinkedDeviceMap', () => {
    it('arma el mapa deviceId → { petId, userId }', async () => {
      repository.findAllLinked.mockResolvedValue([
        buildPet({ id: 'pet-1', userId: 'user-1', deviceId: 'dev-1' }),
        buildPet({ id: 'pet-2', userId: 'user-2', deviceId: 'dev-2' }),
      ]);

      const map = await service.findAllLinkedDeviceMap();

      expect(map).toEqual(
        new Map([
          ['dev-1', { petId: 'pet-1', userId: 'user-1' }],
          ['dev-2', { petId: 'pet-2', userId: 'user-2' }],
        ]),
      );
    });
  });

  describe('setDevice', () => {
    it('vincula el dispositivo y devuelve el Pet de la API', async () => {
      repository.findOwned.mockResolvedValue(buildPet());
      repository.setDevice.mockResolvedValue(buildPet({ deviceId: 'dev-1' }));

      const response = await service.setDevice('user-1', 'pet-1', 'dev-1');

      expect(repository.setDevice).toHaveBeenCalledWith('pet-1', 'dev-1');
      expect(response.deviceId).toBe('dev-1');
      expect(response).not.toHaveProperty('userId');
    });

    it('desvincula con null', async () => {
      repository.findOwned.mockResolvedValue(buildPet({ deviceId: 'dev-1' }));
      repository.setDevice.mockResolvedValue(buildPet());

      const response = await service.setDevice('user-1', 'pet-1', null);

      expect(repository.setDevice).toHaveBeenCalledWith('pet-1', null);
      expect(response.deviceId).toBeNull();
    });

    it('lanza 404 PET_NOT_FOUND y no modifica nada si la mascota es ajena', async () => {
      repository.findOwned.mockResolvedValue(null);

      await expectProblem(
        service.setDevice('user-2', 'pet-1', 'dev-1'),
        404,
        'PET_NOT_FOUND',
      );
      expect(repository.setDevice).not.toHaveBeenCalled();
    });

    it('lanza 409 DEVICE_ALREADY_LINKED si el dispositivo es de otra mascota', async () => {
      repository.findOwned.mockResolvedValue(buildPet());
      repository.setDevice.mockRejectedValue(new UniqueViolationError());

      await expectProblem(
        service.setDevice('user-1', 'pet-1', 'dev-1'),
        409,
        'DEVICE_ALREADY_LINKED',
      );
    });

    it('propaga sin convertir cualquier otro error', async () => {
      const failure = new Error('connection lost');
      repository.findOwned.mockResolvedValue(buildPet());
      repository.setDevice.mockRejectedValue(failure);

      await expect(service.setDevice('user-1', 'pet-1', 'dev-1')).rejects.toBe(
        failure,
      );
    });
  });
});
