import { HttpStatus, Injectable } from '@nestjs/common';
import type { Device as OvenbirdDevice } from '@ovenbird/node';
import { OvenbirdService } from '@ovenbird/node/nest';
import { AppProblemException } from '../common/errors/app-problem.exception.js';
import { type Paginated, paginated } from '../common/pagination/paginated.js';
import type { PaginationQueryDto } from '../common/pagination/pagination-query.dto.js';
import { callOvenbird } from '../ovenbird/ovenbird-error.translator.js';
import {
  type PetResponseDto,
  toPetResponse,
} from '../pets/dto/pet-response.dto.js';
import { PetsService } from '../pets/pets.service.js';
import type { CreatePairingCodeDto } from './dto/create-pairing-code.dto.js';
import {
  type DeviceResponseDto,
  toDeviceResponse,
} from './dto/device-response.dto.js';
import type { LinkDeviceDto } from './dto/link-device.dto.js';
import type { PairingCodeResponseDto } from './dto/pairing-code-response.dto.js';
import {
  type PairingCodeRecord,
  PairingCodesRepository,
} from './pairing-codes.repository.js';

const PAIRING_WINDOW_MS = 10 * 60 * 1000;
const OVENBIRD_PAGE_LIMIT = 100;

function isWithinPairingWindow(
  deviceCreatedAt: Date,
  pairingCodes: PairingCodeRecord[],
): boolean {
  const createdMs = deviceCreatedAt.getTime();
  return pairingCodes.some((code) => {
    const endMs = code.expiresAt.getTime();
    const startMs = Math.min(
      code.createdAt.getTime(),
      endMs - PAIRING_WINDOW_MS,
    );
    return createdMs >= startMs && createdMs <= endMs;
  });
}

@Injectable()
export class DevicesService {
  constructor(
    private readonly ovenbird: OvenbirdService,
    private readonly pairingCodesRepository: PairingCodesRepository,
    private readonly petsService: PetsService,
  ) {}

  async createPairingCode(
    userId: string,
    dto: CreatePairingCodeDto,
  ): Promise<PairingCodeResponseDto> {
    const label = dto.label?.trim() || undefined;
    const created = await callOvenbird(() =>
      this.ovenbird.pairing.createCode(label ? { label } : undefined),
    );

    await this.pairingCodesRepository.create({
      userId,
      code: created.code,
      label: label ?? null,
      expiresAt: created.expiresAt,
    });

    return {
      code: created.code,
      expiresAt: created.expiresAt.toISOString(),
    };
  }

  async listDevices(
    userId: string,
    query: PaginationQueryDto,
  ): Promise<Paginated<DeviceResponseDto>> {
    const [allDevices, linkedMap, userPairingCodes] = await Promise.all([
      this.listAllOvenbirdDevices(),
      this.petsService.findAllLinkedDeviceMap(),
      this.pairingCodesRepository.findByUser(userId),
    ]);

    const visible: DeviceResponseDto[] = [];
    for (const device of allDevices) {
      const link = linkedMap.get(device.deviceId);
      if (link) {
        if (link.userId === userId) {
          visible.push(toDeviceResponse(device, link.petId));
        }
        continue;
      }

      if (isWithinPairingWindow(device.createdAt, userPairingCodes)) {
        visible.push(toDeviceResponse(device, null));
      }
    }

    const offset = (query.page - 1) * query.limit;
    return paginated(
      visible.slice(offset, offset + query.limit),
      query,
      visible.length,
    );
  }

  async linkDevice(
    userId: string,
    petId: string,
    dto: LinkDeviceDto,
  ): Promise<PetResponseDto> {
    const pet = await this.petsService.findOwnedPetOrThrow(userId, petId);

    await callOvenbird(() => this.ovenbird.devices.get(dto.deviceId), {
      notFoundCode: 'DEVICE_NOT_FOUND',
      notFoundDetail: 'Device not found',
    });

    if (pet.deviceId === dto.deviceId) {
      return toPetResponse(pet);
    }

    if (pet.deviceId !== null) {
      throw new AppProblemException(
        HttpStatus.CONFLICT,
        'PET_ALREADY_HAS_DEVICE',
        'Pet already has a linked device',
      );
    }

    return this.petsService.setDevice(userId, petId, dto.deviceId);
  }

  async unlinkDevice(userId: string, petId: string): Promise<void> {
    await this.petsService.setDevice(userId, petId, null);
  }

  private async listAllOvenbirdDevices(): Promise<OvenbirdDevice[]> {
    const devices: OvenbirdDevice[] = [];
    let cursor: string | undefined;

    do {
      const page = await callOvenbird(() =>
        this.ovenbird.devices.list({
          limit: OVENBIRD_PAGE_LIMIT,
          ...(cursor ? { cursor } : {}),
        }),
      );
      devices.push(...page.items);
      cursor = page.nextCursor;
    } while (cursor);

    return devices;
  }
}
