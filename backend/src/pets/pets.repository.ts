import { Injectable } from '@nestjs/common';
import { isUUID } from 'class-validator';
import { PrismaService } from '../database/prisma.service.js';
import {
  isUniqueViolation,
  UniqueViolationError,
} from '../database/unique-violation.error.js';
import type { PetEntity } from './pet.entity.js';

/** Consultas a la tabla `pets`. Única clase de este módulo que conoce Prisma. */
@Injectable()
export class PetsRepository {
  constructor(private readonly prisma: PrismaService) {}

  /** `null` si no existe, es de otro usuario o `petId` no es un UUID. */
  async findOwned(userId: string, petId: string): Promise<PetEntity | null> {
    // La columna es UUID: PostgreSQL rechazaría cualquier otro texto.
    if (!isUUID(petId)) return null;
    return this.prisma.pet.findFirst({ where: { id: petId, userId } });
  }

  findByDeviceId(deviceId: string): Promise<PetEntity | null> {
    return this.prisma.pet.findUnique({ where: { deviceId } });
  }

  findLinkedByUser(userId: string): Promise<PetEntity[]> {
    return this.prisma.pet.findMany({
      where: { userId, deviceId: { not: null } },
    });
  }

  findAllLinked(): Promise<PetEntity[]> {
    return this.prisma.pet.findMany({ where: { deviceId: { not: null } } });
  }

  /** Lanza `UniqueViolationError` si el dispositivo ya está en otra mascota. */
  async setDevice(petId: string, deviceId: string | null): Promise<PetEntity> {
    try {
      return await this.prisma.pet.update({
        where: { id: petId },
        data: { deviceId },
      });
    } catch (error) {
      if (isUniqueViolation(error)) throw new UniqueViolationError();
      throw error;
    }
  }
}
