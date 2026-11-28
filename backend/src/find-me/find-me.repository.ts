import { Injectable } from '@nestjs/common';
import { PrismaService } from '../database/prisma.service.js';

export interface FindMeCommandRecord {
  commandId: string;
  petId: string;
  deviceId: string;
  durationS: number;
  createdAt: Date;
  expiresAt: Date;
}

@Injectable()
export class FindMeRepository {
  constructor(private readonly prisma: PrismaService) {}

  create(input: FindMeCommandRecord): Promise<FindMeCommandRecord> {
    return this.prisma.findMeCommand.create({ data: input });
  }

  findByCommandAndPet(
    commandId: string,
    petId: string,
  ): Promise<FindMeCommandRecord | null> {
    return this.prisma.findMeCommand.findFirst({
      where: { commandId, petId },
    });
  }
}
