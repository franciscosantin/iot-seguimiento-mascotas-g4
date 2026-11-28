import { HttpStatus, Injectable } from '@nestjs/common';
import { OvenbirdService } from '@ovenbird/node/nest';
import { AppProblemException } from '../common/errors/app-problem.exception.js';
import { callOvenbird } from '../ovenbird/ovenbird-error.translator.js';
import { PetsService } from '../pets/pets.service.js';
import type { CreateEmbedTokenDto } from './dto/create-embed-token.dto.js';
import type { EmbedTokenResponseDto } from './dto/embed-token-response.dto.js';

const MAX_EMBED_DEVICES = 50;

@Injectable()
export class EmbedService {
  constructor(
    private readonly ovenbird: OvenbirdService,
    private readonly petsService: PetsService,
  ) {}

  async createToken(
    userId: string,
    dto: CreateEmbedTokenDto,
  ): Promise<EmbedTokenResponseDto> {
    if (dto.petId && dto.deviceIds) {
      throw new AppProblemException(
        HttpStatus.BAD_REQUEST,
        'VALIDATION_ERROR',
        'Provide either petId or deviceIds, not both',
      );
    }

    const deviceIds = await this.resolveAuthorizedDeviceIds(userId, dto);

    const created = await callOvenbird(() =>
      this.ovenbird.embed.createToken({
        deviceIds,
        ...(dto.ttlS !== undefined ? { ttlS: dto.ttlS } : {}),
      }),
    );

    return {
      token: created.token,
      expiresAt: created.expiresAt.toISOString(),
    };
  }

  private async resolveAuthorizedDeviceIds(
    userId: string,
    dto: CreateEmbedTokenDto,
  ): Promise<string[]> {
    if (dto.petId) {
      const pet = await this.petsService.findOwnedPetOrThrow(userId, dto.petId);
      if (!pet.deviceId) {
        throw new AppProblemException(
          HttpStatus.CONFLICT,
          'NO_LINKED_DEVICES',
          'Pet has no linked device',
        );
      }
      return [pet.deviceId];
    }

    const linkedPets = await this.petsService.findLinkedPetsByUser(userId);
    const ownedDeviceIds = linkedPets
      .map((pet) => pet.deviceId)
      .filter((id): id is string => id !== null);

    if (dto.deviceIds) {
      const ownedSet = new Set(ownedDeviceIds);
      const requested = [...new Set(dto.deviceIds)];
      const hasUnauthorized = requested.some((id) => !ownedSet.has(id));
      if (hasUnauthorized) {
        throw new AppProblemException(
          HttpStatus.FORBIDDEN,
          'FORBIDDEN',
          'One or more requested devices do not belong to the authenticated user',
        );
      }
      return requested;
    }

    if (ownedDeviceIds.length === 0) {
      throw new AppProblemException(
        HttpStatus.CONFLICT,
        'NO_LINKED_DEVICES',
        'User has no linked devices',
      );
    }

    return ownedDeviceIds.slice(0, MAX_EMBED_DEVICES);
  }
}
