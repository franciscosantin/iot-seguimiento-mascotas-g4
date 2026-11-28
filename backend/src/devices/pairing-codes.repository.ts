import { Injectable } from '@nestjs/common';
import { PrismaService } from '../database/prisma.service.js';

export interface PairingCodeRecord {
  id: string;
  userId: string;
  code: string;
  label: string | null;
  createdAt: Date;
  expiresAt: Date;
}

export interface CreatePairingCodeInput {
  userId: string;
  code: string;
  label: string | null;
  expiresAt: Date;
}

@Injectable()
export class PairingCodesRepository {
  constructor(private readonly prisma: PrismaService) {}

  create(input: CreatePairingCodeInput): Promise<PairingCodeRecord> {
    return this.prisma.pairingCode.create({ data: input });
  }

  findByUser(userId: string): Promise<PairingCodeRecord[]> {
    return this.prisma.pairingCode.findMany({
      where: { userId },
      orderBy: { expiresAt: 'desc' },
    });
  }
}
