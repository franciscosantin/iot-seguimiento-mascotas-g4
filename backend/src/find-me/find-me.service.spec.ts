import { HttpStatus } from '@nestjs/common';
import type { ConfigService } from '@nestjs/config';
import { jest } from '@jest/globals';
import {
  type Command as OvenbirdCommand,
  OvenbirdNotFoundError,
} from '@ovenbird/node';
import type { OvenbirdService } from '@ovenbird/node/nest';
import type { EnvironmentVariables } from '../common/config/env.validation.js';
import { AppProblemException } from '../common/errors/app-problem.exception.js';
import type { PetEntity } from '../pets/pet.entity.js';
import type { PetsService } from '../pets/pets.service.js';
import type {
  FindMeCommandRecord,
  FindMeRepository,
} from './find-me.repository.js';
import { FindMeService } from './find-me.service.js';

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

function buildCommand(
  overrides: Partial<OvenbirdCommand> = {},
): OvenbirdCommand {
  return {
    commandId: 'cmd-1',
    deviceId: 'dev-1',
    dps: { find_me: 10 },
    status: 'pending',
    createdAt: new Date('2026-11-27T12:00:00.000Z'),
    updatedAt: new Date('2026-11-27T12:00:00.000Z'),
    expiresAt: new Date('2026-11-27T12:05:30.000Z'),
    ...overrides,
  };
}

function buildRecord(
  overrides: Partial<FindMeCommandRecord> = {},
): FindMeCommandRecord {
  return {
    commandId: 'cmd-1',
    petId: 'pet-1',
    deviceId: 'dev-1',
    durationS: 10,
    createdAt: new Date('2026-11-27T12:00:00.000Z'),
    expiresAt: new Date('2026-11-27T12:05:30.000Z'),
    ...overrides,
  };
}

describe('FindMeService', () => {
  const ovenbird = {
    commands: {
      send: jest.fn<OvenbirdService['commands']['send']>(),
      get: jest.fn<OvenbirdService['commands']['get']>(),
    },
  };

  const petsService = {
    findOwnedPetOrThrow: jest.fn<PetsService['findOwnedPetOrThrow']>(),
  };

  const findMeRepository = {
    create: jest.fn<FindMeRepository['create']>(),
    findByCommandAndPet: jest.fn<FindMeRepository['findByCommandAndPet']>(),
  };

  const configService = {
    get: jest.fn(() => 330),
  };

  const service = new FindMeService(
    ovenbird as unknown as OvenbirdService,
    petsService as unknown as PetsService,
    findMeRepository as unknown as FindMeRepository,
    configService as unknown as ConfigService<EnvironmentVariables, true>,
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
    configService.get.mockReturnValue(330);
  });

  describe('sendFindMe', () => {
    it('usa durationS=10 por defecto, envía find_me con ttlS configurado y persiste el comando', async () => {
      petsService.findOwnedPetOrThrow.mockResolvedValue(buildPet());
      ovenbird.commands.send.mockResolvedValue(buildCommand());
      findMeRepository.create.mockResolvedValue(buildRecord());

      const response = await service.sendFindMe('user-1', 'pet-1', {});

      expect(ovenbird.commands.send).toHaveBeenCalledWith('dev-1', {
        dps: { find_me: 10 },
        ttlS: 330,
      });
      expect(findMeRepository.create).toHaveBeenCalledWith({
        commandId: 'cmd-1',
        petId: 'pet-1',
        deviceId: 'dev-1',
        durationS: 10,
        createdAt: new Date('2026-11-27T12:00:00.000Z'),
        expiresAt: new Date('2026-11-27T12:05:30.000Z'),
      });
      expect(response).toEqual({
        commandId: 'cmd-1',
        petId: 'pet-1',
        deviceId: 'dev-1',
        durationS: 10,
        status: 'pending',
        createdAt: '2026-11-27T12:00:00.000Z',
        expiresAt: '2026-11-27T12:05:30.000Z',
      });
    });

    it('acepta durationS=0 (detener) y devuelve status "acked" si Ovenbird confirma en el acto', async () => {
      petsService.findOwnedPetOrThrow.mockResolvedValue(buildPet());
      ovenbird.commands.send.mockResolvedValue(
        buildCommand({ dps: { find_me: 0 }, status: 'acked' }),
      );
      findMeRepository.create.mockResolvedValue(buildRecord({ durationS: 0 }));

      const response = await service.sendFindMe('user-1', 'pet-1', {
        durationS: 0,
      });

      expect(ovenbird.commands.send).toHaveBeenCalledWith('dev-1', {
        dps: { find_me: 0 },
        ttlS: 330,
      });
      expect(response.durationS).toBe(0);
      expect(response.status).toBe('acked');
    });

    it('lanza 409 PET_WITHOUT_DEVICE si la mascota no tiene collar', async () => {
      petsService.findOwnedPetOrThrow.mockResolvedValue(
        buildPet({ deviceId: null }),
      );

      await expectProblem(
        service.sendFindMe('user-1', 'pet-1', { durationS: 15 }),
        HttpStatus.CONFLICT,
        'PET_WITHOUT_DEVICE',
      );
      expect(ovenbird.commands.send).not.toHaveBeenCalled();
    });
  });

  describe('getCommandStatus', () => {
    it('devuelve el estado actualizado desde Ovenbird (mapeando sent → pending)', async () => {
      petsService.findOwnedPetOrThrow.mockResolvedValue(buildPet());
      findMeRepository.findByCommandAndPet.mockResolvedValue(buildRecord());
      ovenbird.commands.get.mockResolvedValue(
        buildCommand({
          status: 'sent',
          updatedAt: new Date('2026-11-27T12:00:05.000Z'),
        }),
      );

      const result = await service.getCommandStatus('user-1', 'pet-1', 'cmd-1');

      expect(result).toEqual({
        commandId: 'cmd-1',
        petId: 'pet-1',
        deviceId: 'dev-1',
        status: 'pending',
        detail: null,
        updatedAt: '2026-11-27T12:00:05.000Z',
      });
    });

    it('incluye detail cuando el comando falló', async () => {
      petsService.findOwnedPetOrThrow.mockResolvedValue(buildPet());
      findMeRepository.findByCommandAndPet.mockResolvedValue(buildRecord());
      ovenbird.commands.get.mockResolvedValue(
        buildCommand({
          status: 'failed',
          result: { result: 'error', detail: 'no_response' },
          updatedAt: new Date('2026-11-27T12:01:00.000Z'),
        }),
      );

      const result = await service.getCommandStatus('user-1', 'pet-1', 'cmd-1');

      expect(result.status).toBe('failed');
      expect(result.detail).toBe('no_response');
    });

    it('lanza 404 COMMAND_NOT_FOUND si no existe en find_me_commands para esa mascota', async () => {
      petsService.findOwnedPetOrThrow.mockResolvedValue(buildPet());
      findMeRepository.findByCommandAndPet.mockResolvedValue(null);

      await expectProblem(
        service.getCommandStatus('user-1', 'pet-1', 'cmd-other'),
        HttpStatus.NOT_FOUND,
        'COMMAND_NOT_FOUND',
      );
      expect(ovenbird.commands.get).not.toHaveBeenCalled();
    });

    it('lanza 404 COMMAND_NOT_FOUND si la mascota cambió de collar o fue desvinculada', async () => {
      petsService.findOwnedPetOrThrow.mockResolvedValue(
        buildPet({ deviceId: 'dev-2' }),
      );
      findMeRepository.findByCommandAndPet.mockResolvedValue(
        buildRecord({ deviceId: 'dev-1' }),
      );

      await expectProblem(
        service.getCommandStatus('user-1', 'pet-1', 'cmd-1'),
        HttpStatus.NOT_FOUND,
        'COMMAND_NOT_FOUND',
      );
    });

    it('traduce OvenbirdNotFoundError a 404 COMMAND_NOT_FOUND', async () => {
      petsService.findOwnedPetOrThrow.mockResolvedValue(buildPet());
      findMeRepository.findByCommandAndPet.mockResolvedValue(buildRecord());
      ovenbird.commands.get.mockRejectedValue(
        new OvenbirdNotFoundError(404, 'not_found', 'Missing'),
      );

      await expectProblem(
        service.getCommandStatus('user-1', 'pet-1', 'cmd-1'),
        HttpStatus.NOT_FOUND,
        'COMMAND_NOT_FOUND',
      );
    });
  });
});
