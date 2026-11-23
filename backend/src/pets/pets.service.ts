import { HttpStatus, Injectable } from '@nestjs/common';
import { AppProblemException } from '../common/errors/app-problem.exception.js';
import { UniqueViolationError } from '../database/unique-violation.error.js';
import { type PetResponseDto, toPetResponse } from './dto/pet-response.dto.js';
import type { PetEntity } from './pet.entity.js';
import { PetsRepository } from './pets.repository.js';

@Injectable()
export class PetsService {
  constructor(private readonly petsRepository: PetsRepository) {}

  // --- Contrato para otros módulos (PLAN_TAREAS_BACKEND.md, consideración 2) ---

  /** Mascota inexistente, ajena o con `petId` mal formado: siempre `404 PET_NOT_FOUND`. */
  async findOwnedPetOrThrow(userId: string, petId: string): Promise<PetEntity> {
    const pet = await this.petsRepository.findOwned(userId, petId);
    if (!pet) {
      throw new AppProblemException(
        HttpStatus.NOT_FOUND,
        'PET_NOT_FOUND',
        'Pet not found',
      );
    }
    return pet;
  }

  findByDeviceId(deviceId: string): Promise<PetEntity | null> {
    return this.petsRepository.findByDeviceId(deviceId);
  }

  findLinkedPetsByUser(userId: string): Promise<PetEntity[]> {
    return this.petsRepository.findLinkedByUser(userId);
  }

  /** `deviceId` → `{ petId, userId }` de todas las mascotas con collar. */
  async findAllLinkedDeviceMap(): Promise<
    Map<string, { petId: string; userId: string }>
  > {
    const map = new Map<string, { petId: string; userId: string }>();
    for (const pet of await this.petsRepository.findAllLinked()) {
      if (pet.deviceId) {
        map.set(pet.deviceId, { petId: pet.id, userId: pet.userId });
      }
    }
    return map;
  }

  /** Vincula (`deviceId`) o desvincula (`null`). `409 DEVICE_ALREADY_LINKED` si el collar es de otra mascota. */
  async setDevice(
    userId: string,
    petId: string,
    deviceId: string | null,
  ): Promise<PetResponseDto> {
    const pet = await this.findOwnedPetOrThrow(userId, petId);
    try {
      return toPetResponse(
        await this.petsRepository.setDevice(pet.id, deviceId),
      );
    } catch (error) {
      if (error instanceof UniqueViolationError) {
        throw new AppProblemException(
          HttpStatus.CONFLICT,
          'DEVICE_ALREADY_LINKED',
          'Device is already linked to another pet',
        );
      }
      throw error;
    }
  }
}
