import { HttpStatus } from '@nestjs/common';
import { jest } from '@jest/globals';
import {
  type Device as OvenbirdDevice,
  OvenbirdNotFoundError,
} from '@ovenbird/node';
import type { OvenbirdService } from '@ovenbird/node/nest';
import { AppProblemException } from '../common/errors/app-problem.exception.js';
import type { PetEntity } from '../pets/pet.entity.js';
import type { PetsService } from '../pets/pets.service.js';
import { DevicesService } from './devices.service.js';
import type {
  PairingCodeRecord,
  PairingCodesRepository,
} from './pairing-codes.repository.js';

function buildDevice(overrides: Partial<OvenbirdDevice> = {}): OvenbirdDevice {
  return {
    deviceId: 'dev-1',
    productId: 'ob.lora.unit',
    uid: 'A1B2C3D4E5F6',
    name: 'Unidad 01',
    online: true,
    lastSeenAt: new Date('2026-11-27T12:05:00.000Z'),
    createdAt: new Date('2026-11-27T12:05:00.000Z'),
    metadata: {},
    connection: 'ble-bridge',
    ...overrides,
  };
}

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
    createdAt: new Date('2026-11-27T10:00:00.000Z'),
    updatedAt: new Date('2026-11-27T10:00:00.000Z'),
    ...overrides,
  };
}

function buildPairingCode(
  overrides: Partial<PairingCodeRecord> = {},
): PairingCodeRecord {
  return {
    id: 'pc-1',
    userId: 'user-1',
    code: 'PAIR-1234',
    label: 'Unidad 01',
    createdAt: new Date('2026-11-27T12:00:00.000Z'),
    expiresAt: new Date('2026-11-27T12:10:00.000Z'),
    ...overrides,
  };
}

describe('DevicesService', () => {
  const ovenbird = {
    pairing: {
      createCode: jest.fn<OvenbirdService['pairing']['createCode']>(),
    },
    devices: {
      list: jest.fn<OvenbirdService['devices']['list']>(),
      get: jest.fn<OvenbirdService['devices']['get']>(),
    },
  };

  const pairingCodesRepository = {
    create: jest.fn<PairingCodesRepository['create']>(),
    findByUser: jest.fn<PairingCodesRepository['findByUser']>(),
  };

  const petsService = {
    findOwnedPetOrThrow: jest.fn<PetsService['findOwnedPetOrThrow']>(),
    findAllLinkedDeviceMap: jest.fn<PetsService['findAllLinkedDeviceMap']>(),
    setDevice: jest.fn<PetsService['setDevice']>(),
  };

  const service = new DevicesService(
    ovenbird as unknown as OvenbirdService,
    pairingCodesRepository as unknown as PairingCodesRepository,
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

  describe('createPairingCode', () => {
    it('solicita el código a Ovenbird, lo persiste y devuelve code y expiresAt en ISO UTC', async () => {
      const expiresAt = new Date('2026-11-27T12:10:00.000Z');
      ovenbird.pairing.createCode.mockResolvedValue({
        code: 'ABCD1234',
        expiresAt,
      });
      pairingCodesRepository.create.mockResolvedValue(
        buildPairingCode({ code: 'ABCD1234', expiresAt }),
      );

      const result = await service.createPairingCode('user-1', {
        label: '  Collar 1  ',
      });

      expect(ovenbird.pairing.createCode).toHaveBeenCalledWith({
        label: 'Collar 1',
      });
      expect(pairingCodesRepository.create).toHaveBeenCalledWith({
        userId: 'user-1',
        code: 'ABCD1234',
        label: 'Collar 1',
        expiresAt,
      });
      expect(result).toEqual({
        code: 'ABCD1234',
        expiresAt: '2026-11-27T12:10:00.000Z',
      });
    });
  });

  describe('listDevices', () => {
    it('devuelve solo dispositivos vinculados al usuario y libres dentro de la ventana de 10 min', async () => {
      ovenbird.devices.list.mockResolvedValue({
        items: [
          buildDevice({
            deviceId: 'dev-mine-linked',
            createdAt: new Date('2026-11-20T00:00:00.000Z'),
          }),
          buildDevice({
            deviceId: 'dev-other-linked',
            createdAt: new Date('2026-11-27T12:05:00.000Z'),
          }),
          buildDevice({
            deviceId: 'dev-free-in-window',
            createdAt: new Date('2026-11-27T12:05:00.000Z'),
            lastSeenAt: null,
          }),
          buildDevice({
            deviceId: 'dev-free-too-old',
            createdAt: new Date('2026-11-27T11:59:59.000Z'),
          }),
          buildDevice({
            deviceId: 'dev-free-too-late',
            createdAt: new Date('2026-11-27T12:10:01.000Z'),
          }),
        ],
      });
      petsService.findAllLinkedDeviceMap.mockResolvedValue(
        new Map([
          ['dev-mine-linked', { petId: 'pet-1', userId: 'user-1' }],
          ['dev-other-linked', { petId: 'pet-2', userId: 'user-2' }],
        ]),
      );
      pairingCodesRepository.findByUser.mockResolvedValue([buildPairingCode()]);

      const result = await service.listDevices('user-1', {
        page: 1,
        limit: 20,
      });

      expect(result.meta).toEqual({ page: 1, limit: 20, total: 2 });
      expect(result.data).toEqual([
        {
          deviceId: 'dev-mine-linked',
          name: 'Unidad 01',
          productId: 'ob.lora.unit',
          online: true,
          lastSeenAt: '2026-11-27T12:05:00.000Z',
          petId: 'pet-1',
        },
        {
          deviceId: 'dev-free-in-window',
          name: 'Unidad 01',
          productId: 'ob.lora.unit',
          online: true,
          lastSeenAt: null,
          petId: null,
        },
      ]);
    });

    it('recorre páginas con cursor de Ovenbird y pagina la respuesta', async () => {
      ovenbird.devices.list
        .mockResolvedValueOnce({
          items: [
            buildDevice({ deviceId: 'dev-1' }),
            buildDevice({ deviceId: 'dev-2' }),
          ],
          nextCursor: 'cursor-2',
        })
        .mockResolvedValueOnce({
          items: [buildDevice({ deviceId: 'dev-3' })],
        });
      petsService.findAllLinkedDeviceMap.mockResolvedValue(new Map());
      pairingCodesRepository.findByUser.mockResolvedValue([buildPairingCode()]);

      const page2 = await service.listDevices('user-1', { page: 2, limit: 2 });

      expect(ovenbird.devices.list).toHaveBeenCalledTimes(2);
      expect(page2.meta).toEqual({ page: 2, limit: 2, total: 3 });
      expect(page2.data.map((d) => d.deviceId)).toEqual(['dev-3']);
    });
  });

  describe('linkDevice', () => {
    it('vincula el dispositivo cuando existe en Ovenbird y la mascota está libre', async () => {
      petsService.findOwnedPetOrThrow.mockResolvedValue(buildPet());
      ovenbird.devices.get.mockResolvedValue(buildDevice());
      petsService.setDevice.mockResolvedValue({
        id: 'pet-1',
        name: 'Michi',
        species: 'cat',
        breed: null,
        birthDate: null,
        photoUrl: null,
        deviceId: 'dev-1',
        createdAt: '2026-11-27T10:00:00.000Z',
        updatedAt: '2026-11-27T10:05:00.000Z',
      });

      const result = await service.linkDevice('user-1', 'pet-1', {
        deviceId: 'dev-1',
      });

      expect(ovenbird.devices.get).toHaveBeenCalledWith('dev-1');
      expect(petsService.setDevice).toHaveBeenCalledWith(
        'user-1',
        'pet-1',
        'dev-1',
      );
      expect(result.deviceId).toBe('dev-1');
    });

    it('es idempotente si la mascota ya tiene vinculado ese mismo deviceId', async () => {
      petsService.findOwnedPetOrThrow.mockResolvedValue(
        buildPet({ deviceId: 'dev-1' }),
      );
      ovenbird.devices.get.mockResolvedValue(
        buildDevice({ deviceId: 'dev-1' }),
      );

      const result = await service.linkDevice('user-1', 'pet-1', {
        deviceId: 'dev-1',
      });

      expect(result.deviceId).toBe('dev-1');
      expect(petsService.setDevice).not.toHaveBeenCalled();
    });

    it('lanza 409 PET_ALREADY_HAS_DEVICE si la mascota ya tiene otro dispositivo', async () => {
      petsService.findOwnedPetOrThrow.mockResolvedValue(
        buildPet({ deviceId: 'dev-old' }),
      );
      ovenbird.devices.get.mockResolvedValue(
        buildDevice({ deviceId: 'dev-new' }),
      );

      await expectProblem(
        service.linkDevice('user-1', 'pet-1', { deviceId: 'dev-new' }),
        HttpStatus.CONFLICT,
        'PET_ALREADY_HAS_DEVICE',
      );
      expect(petsService.setDevice).not.toHaveBeenCalled();
    });

    it('lanza 404 DEVICE_NOT_FOUND si el dispositivo no existe en Ovenbird', async () => {
      petsService.findOwnedPetOrThrow.mockResolvedValue(buildPet());
      ovenbird.devices.get.mockRejectedValue(
        new OvenbirdNotFoundError(404, 'not_found', 'Missing'),
      );

      await expectProblem(
        service.linkDevice('user-1', 'pet-1', { deviceId: 'dev-404' }),
        HttpStatus.NOT_FOUND,
        'DEVICE_NOT_FOUND',
      );
    });

    it('propaga 409 DEVICE_ALREADY_LINKED si el collar pertenece a otra mascota', async () => {
      petsService.findOwnedPetOrThrow.mockResolvedValue(buildPet());
      ovenbird.devices.get.mockResolvedValue(buildDevice());
      petsService.setDevice.mockRejectedValue(
        new AppProblemException(
          HttpStatus.CONFLICT,
          'DEVICE_ALREADY_LINKED',
          'Device is already linked to another pet',
        ),
      );

      await expectProblem(
        service.linkDevice('user-1', 'pet-1', { deviceId: 'dev-1' }),
        HttpStatus.CONFLICT,
        'DEVICE_ALREADY_LINKED',
      );
    });
  });

  describe('unlinkDevice', () => {
    it('desvincula delegando a PetsService.setDevice con null', async () => {
      petsService.setDevice.mockResolvedValue({
        id: 'pet-1',
        name: 'Michi',
        species: 'cat',
        breed: null,
        birthDate: null,
        photoUrl: null,
        deviceId: null,
        createdAt: '2026-11-27T10:00:00.000Z',
        updatedAt: '2026-11-27T10:05:00.000Z',
      });

      await expect(
        service.unlinkDevice('user-1', 'pet-1'),
      ).resolves.toBeUndefined();
      expect(petsService.setDevice).toHaveBeenCalledWith(
        'user-1',
        'pet-1',
        null,
      );
    });
  });
});
