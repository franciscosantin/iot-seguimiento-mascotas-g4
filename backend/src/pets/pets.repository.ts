import { Injectable } from '@nestjs/common';
import { isUUID } from 'class-validator';
import { PrismaService } from '../database/prisma.service.js';
import {
  isUniqueViolation,
  UniqueViolationError,
} from '../database/unique-violation.error.js';
import type { PetEntity } from './pet.entity.js';

export interface PetData {
  name: string;
  species: string;
  breed: string | null;
  birthDate: Date | null;
  photoUrl: string | null;
}

/**
 * Consultas a la tabla `pets`. Única clase de este módulo que conoce Prisma.
 *
 * `petId` puede venir de la URL: la columna es UUID y PostgreSQL rechazaría
 * cualquier otro texto, así que un id mal formado se trata como inexistente.
 */
@Injectable()
export class PetsRepository {
  constructor(private readonly prisma: PrismaService) {}

  /** `null` si no existe, es de otro usuario o `petId` no es un UUID. */
  async findOwned(userId: string, petId: string): Promise<PetEntity | null> {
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

  /** Una página de las mascotas del usuario (las más nuevas primero) y el total. */
  async listByUser(
    userId: string,
    skip: number,
    take: number,
  ): Promise<{ items: PetEntity[]; total: number }> {
    const where = { userId };
    const [items, total] = await this.prisma.$transaction([
      this.prisma.pet.findMany({
        where,
        // `id` desempata: el orden es estable entre páginas.
        orderBy: [{ createdAt: 'desc' }, { id: 'asc' }],
        skip,
        take,
      }),
      this.prisma.pet.count({ where }),
    ]);
    return { items, total };
  }

  create(userId: string, data: PetData): Promise<PetEntity> {
    return this.prisma.pet.create({ data: { ...data, userId } });
  }

  /**
   * Modifica solo si la mascota es del usuario (el dueño va en el WHERE).
   * `null` si no existe o es ajena. Un campo `undefined` no se toca.
   */
  async update(
    userId: string,
    petId: string,
    data: Partial<PetData>,
  ): Promise<PetEntity | null> {
    if (!isUUID(petId)) return null;
    const [pet] = await this.prisma.pet.updateManyAndReturn({
      where: { id: petId, userId },
      data,
    });
    return pet ?? null;
  }

  /** Borra solo si la mascota es del usuario. `false` si no existe o es ajena. */
  async delete(userId: string, petId: string): Promise<boolean> {
    if (!isUUID(petId)) return false;
    const { count } = await this.prisma.pet.deleteMany({
      where: { id: petId, userId },
    });
    return count > 0;
  }
}
