import { HttpStatus, Injectable } from '@nestjs/common';
import { AppProblemException } from '../common/errors/app-problem.exception.js';
import {
  type Paginated,
  paginated,
} from '../common/pagination/paginated.js';
import type { PaginationQueryDto } from '../common/pagination/pagination-query.dto.js';
import { UniqueViolationError } from '../database/unique-violation.error.js';
import type { CreatePetDto } from './dto/create-pet.dto.js';
import { type PetResponseDto, toPetResponse } from './dto/pet-response.dto.js';
import type { UpdatePetDto } from './dto/update-pet.dto.js';
import type { PetEntity } from './pet.entity.js';
import { PetsRepository } from './pets.repository.js';

/** Mascota inexistente, ajena o con id mal formado: mismo error, para no revelar que existe. */
function petNotFound(): AppProblemException {
  return new AppProblemException(
    HttpStatus.NOT_FOUND,
    'PET_NOT_FOUND',
    'Pet not found',
  );
}

/**
 * Fecha de nacimiento: se guarda el día tal como lo escribió el cliente
 * (los primeros 10 caracteres), sin convertir zonas horarias.
 */
function toBirthDate(value: string | null | undefined): Date | null | undefined {
  return value == null ? value : new Date(value.slice(0, 10));
}

@Injectable()
export class PetsService {
  constructor(private readonly petsRepository: PetsRepository) {}

  // --- CRUD de las rutas /pets ---

  async list(
    userId: string,
    query: PaginationQueryDto,
  ): Promise<Paginated<PetResponseDto>> {
    const { items, total } = await this.petsRepository.listByUser(
      userId,
      (query.page - 1) * query.limit,
      query.limit,
    );
    return paginated(items.map(toPetResponse), query, total);
  }

  async create(userId: string, dto: CreatePetDto): Promise<PetResponseDto> {
    const pet = await this.petsRepository.create(userId, {
      name: dto.name,
      species: dto.species,
      breed: dto.breed ?? null,
      birthDate: toBirthDate(dto.birthDate) ?? null,
      photoUrl: dto.photoUrl ?? null,
    });
    return toPetResponse(pet);
  }

  async getOne(userId: string, petId: string): Promise<PetResponseDto> {
    return toPetResponse(await this.findOwnedPetOrThrow(userId, petId));
  }

  /** Campo ausente: no se toca. `null` borra un opcional y se ignora en `name`/`species`. */
  async update(
    userId: string,
    petId: string,
    dto: UpdatePetDto,
  ): Promise<PetResponseDto> {
    const pet = await this.petsRepository.update(userId, petId, {
      name: dto.name ?? undefined,
      species: dto.species ?? undefined,
      breed: dto.breed,
      birthDate: toBirthDate(dto.birthDate),
      photoUrl: dto.photoUrl,
    });
    if (!pet) throw petNotFound();
    return toPetResponse(pet);
  }

  /** Al borrar la fila el dispositivo queda libre y sus comandos se borran en cascada. */
  async remove(userId: string, petId: string): Promise<void> {
    if (!(await this.petsRepository.delete(userId, petId))) {
      throw petNotFound();
    }
  }

  // --- Contrato para otros módulos (PLAN_TAREAS_BACKEND.md, consideración 2) ---

  /** Mascota inexistente, ajena o con `petId` mal formado: siempre `404 PET_NOT_FOUND`. */
  async findOwnedPetOrThrow(userId: string, petId: string): Promise<PetEntity> {
    const pet = await this.petsRepository.findOwned(userId, petId);
    if (!pet) throw petNotFound();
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
