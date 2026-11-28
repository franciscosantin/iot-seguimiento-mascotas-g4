import { HttpStatus } from '@nestjs/common';
import { jest } from '@jest/globals';
import type { OvenbirdService } from '@ovenbird/node/nest';
import { AppProblemException } from '../common/errors/app-problem.exception.js';
import type { PetEntity } from '../pets/pet.entity.js';
import type { PetsService } from '../pets/pets.service.js';
import { EmbedService } from './embed.service.js';

function buildPet(overrides: Partial<PetEntity> = {}): PetEntity {
  return {
    id: 'pet-1',
    userId: 'user-1',
    name: 'Michi',
    species: 'cat',
    breed: null,
    birthDate: null,
    photoUrl: null,
    deviceId: 'dev-1',
    createdAt: new Date('2026-11-27T10:00:00.000Z'),
    updatedAt: new Date('2026-11-27T10:00:00.000Z'),
    ...overrides,
  };
}

describe('EmbedService', () => {
  const ovenbird = {
    embed: {
      createToken: jest.fn<OvenbirdService['embed']['createToken']>(),
    },
  };

  const petsService = {
    findOwnedPetOrThrow: jest.fn<PetsService['findOwnedPetOrThrow']>(),
    findLinkedPetsByUser: jest.fn<PetsService['findLinkedPetsByUser']>(),
  };

  const service = new EmbedService(
    ovenbird as unknown as OvenbirdService,
    petsService as unknown as PetsService,
  );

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

  it('emite token para todos los dispositivos vinculados del usuario cuando no se pasan filtros', async () => {
    const expiresAt = new Date('2026-11-27T12:15:00.000Z');
    petsService.findLinkedPetsByUser.mockResolvedValue([
      buildPet({ id: 'pet-1', deviceId: 'dev-1' }),
      buildPet({ id: 'pet-2', deviceId: 'dev-2' }),
    ]);
    ovenbird.embed.createToken.mockResolvedValue({
      token: 'embed-jwt',
      expiresAt,
    });

    const result = await service.createToken('user-1', { ttlS: 600 });

    expect(ovenbird.embed.createToken).toHaveBeenCalledWith({
      deviceIds: ['dev-1', 'dev-2'],
      ttlS: 600,
    });
    expect(result).toEqual({
      token: 'embed-jwt',
      expiresAt: '2026-11-27T12:15:00.000Z',
    });
  });

  it('lanza 409 NO_LINKED_DEVICES si el usuario no tiene dispositivos vinculados', async () => {
    petsService.findLinkedPetsByUser.mockResolvedValue([]);

    await expectProblem(
      service.createToken('user-1', {}),
      HttpStatus.CONFLICT,
      'NO_LINKED_DEVICES',
    );
    expect(ovenbird.embed.createToken).not.toHaveBeenCalled();
  });

  it('filtra por petId propio con collar vinculado', async () => {
    const expiresAt = new Date('2026-11-27T12:15:00.000Z');
    petsService.findOwnedPetOrThrow.mockResolvedValue(
      buildPet({ id: 'pet-1', deviceId: 'dev-1' }),
    );
    ovenbird.embed.createToken.mockResolvedValue({
      token: 'embed-jwt',
      expiresAt,
    });

    await service.createToken('user-1', { petId: 'pet-1' });

    expect(ovenbird.embed.createToken).toHaveBeenCalledWith({
      deviceIds: ['dev-1'],
    });
  });

  it('lanza 409 NO_LINKED_DEVICES si el petId indicado no tiene collar', async () => {
    petsService.findOwnedPetOrThrow.mockResolvedValue(
      buildPet({ id: 'pet-1', deviceId: null }),
    );

    await expectProblem(
      service.createToken('user-1', { petId: 'pet-1' }),
      HttpStatus.CONFLICT,
      'NO_LINKED_DEVICES',
    );
  });

  it('emite token para deviceIds propios y deduplica repetidos', async () => {
    const expiresAt = new Date('2026-11-27T12:15:00.000Z');
    petsService.findLinkedPetsByUser.mockResolvedValue([
      buildPet({ id: 'pet-1', deviceId: 'dev-1' }),
      buildPet({ id: 'pet-2', deviceId: 'dev-2' }),
    ]);
    ovenbird.embed.createToken.mockResolvedValue({
      token: 'embed-jwt',
      expiresAt,
    });

    await service.createToken('user-1', { deviceIds: ['dev-2', 'dev-2'] });

    expect(ovenbird.embed.createToken).toHaveBeenCalledWith({
      deviceIds: ['dev-2'],
    });
  });

  it('lanza 403 FORBIDDEN si deviceIds incluye un dispositivo ajeno o no vinculado', async () => {
    petsService.findLinkedPetsByUser.mockResolvedValue([
      buildPet({ id: 'pet-1', deviceId: 'dev-1' }),
    ]);

    await expectProblem(
      service.createToken('user-1', { deviceIds: ['dev-1', 'dev-other'] }),
      HttpStatus.FORBIDDEN,
      'FORBIDDEN',
    );
    expect(ovenbird.embed.createToken).not.toHaveBeenCalled();
  });

  it('lanza 400 VALIDATION_ERROR si se envían petId y deviceIds al mismo tiempo', async () => {
    await expectProblem(
      service.createToken('user-1', { petId: 'pet-1', deviceIds: ['dev-1'] }),
      HttpStatus.BAD_REQUEST,
      'VALIDATION_ERROR',
    );
  });
});
