import { Injectable } from '@nestjs/common';
import { isUUID } from 'class-validator';
import { PrismaService } from '../database/prisma.service.js';
import {
  isUniqueViolation,
  UniqueViolationError,
} from '../database/unique-violation.error.js';
import type { UserEntity } from './user.entity.js';

export interface NewUser {
  email: string;
  passwordHash: string;
  name: string;
  phone: string | null;
}

/** Consultas a la tabla `users`. Única clase de este módulo que conoce Prisma. */
@Injectable()
export class UsersRepository {
  constructor(private readonly prisma: PrismaService) {}

  /** Lanza `UniqueViolationError` si el email ya está registrado. */
  async create(data: NewUser): Promise<UserEntity> {
    try {
      return await this.prisma.user.create({ data });
    } catch (error) {
      if (isUniqueViolation(error)) throw new UniqueViolationError();
      throw error;
    }
  }

  findByEmail(email: string): Promise<UserEntity | null> {
    return this.prisma.user.findUnique({ where: { email } });
  }

  async findById(id: string): Promise<UserEntity | null> {
    // La columna es UUID: PostgreSQL rechazaría cualquier otro texto.
    if (!isUUID(id)) return null;
    return this.prisma.user.findUnique({ where: { id } });
  }
}
