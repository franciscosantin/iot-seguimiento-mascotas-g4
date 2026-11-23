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
    findOwned: vi.fn(),
    findByDeviceId: vi.fn(),
    findLinkedByUser: vi.fn(),
    findAllLinked: vi.fn(),
    setDevice: vi.fn(),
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
    vi.resetAllMocks();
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
