import { HttpStatus, Injectable } from '@nestjs/common';
import { ConfigService } from '@nestjs/config';
import type { Command as OvenbirdCommand } from '@ovenbird/node';
import { OvenbirdService } from '@ovenbird/node/nest';
import type { EnvironmentVariables } from '../common/config/env.validation.js';
import { AppProblemException } from '../common/errors/app-problem.exception.js';
import { callOvenbird } from '../ovenbird/ovenbird-error.translator.js';
import { PetsService } from '../pets/pets.service.js';
import type {
  ApiCommandStatus,
  CommandStatusResponseDto,
} from './dto/command-status-response.dto.js';
import type {
  FindMeCommandResponseDto,
  FindMeInitialStatus,
} from './dto/find-me-command-response.dto.js';
import type { SendFindMeDto } from './dto/send-find-me.dto.js';
import { FindMeRepository } from './find-me.repository.js';

const DEFAULT_DURATION_S = 10;

function mapInitialStatus(
  status: OvenbirdCommand['status'],
): FindMeInitialStatus {
  return status === 'acked' ? 'acked' : 'pending';
}

function mapCommandStatus(status: OvenbirdCommand['status']): ApiCommandStatus {
  if (status === 'sent') return 'pending';
  return status;
}

@Injectable()
export class FindMeService {
  constructor(
    private readonly ovenbird: OvenbirdService,
    private readonly petsService: PetsService,
    private readonly findMeRepository: FindMeRepository,
    private readonly configService: ConfigService<EnvironmentVariables, true>,
  ) {}

  async sendFindMe(
    userId: string,
    petId: string,
    dto: SendFindMeDto,
  ): Promise<FindMeCommandResponseDto> {
    const pet = await this.petsService.findOwnedPetOrThrow(userId, petId);
    if (!pet.deviceId) {
      throw new AppProblemException(
        HttpStatus.CONFLICT,
        'PET_WITHOUT_DEVICE',
        'Pet does not have a linked device',
      );
    }

    const durationS = dto.durationS ?? DEFAULT_DURATION_S;
    const ttlS = this.configService.get('FIND_ME_TTL_S', { infer: true });
    const deviceId = pet.deviceId;

    const command = await callOvenbird(() =>
      this.ovenbird.commands.send(deviceId, {
        dps: { find_me: durationS },
        ttlS,
      }),
    );

    await this.findMeRepository.create({
      commandId: command.commandId,
      petId: pet.id,
      deviceId,
      durationS,
      createdAt: command.createdAt,
      expiresAt: command.expiresAt,
    });

    return {
      commandId: command.commandId,
      petId: pet.id,
      deviceId,
      durationS,
      status: mapInitialStatus(command.status),
      createdAt: command.createdAt.toISOString(),
      expiresAt: command.expiresAt.toISOString(),
    };
  }

  async getCommandStatus(
    userId: string,
    petId: string,
    commandId: string,
  ): Promise<CommandStatusResponseDto> {
    const pet = await this.petsService.findOwnedPetOrThrow(userId, petId);
    const record = await this.findMeRepository.findByCommandAndPet(
      commandId,
      pet.id,
    );

    if (!record || !pet.deviceId || record.deviceId !== pet.deviceId) {
      throw new AppProblemException(
        HttpStatus.NOT_FOUND,
        'COMMAND_NOT_FOUND',
        'Command not found',
      );
    }

    const command = await callOvenbird(
      () => this.ovenbird.commands.get(commandId),
      {
        notFoundCode: 'COMMAND_NOT_FOUND',
        notFoundDetail: 'Command not found',
      },
    );

    return {
      commandId: command.commandId,
      petId: pet.id,
      deviceId: record.deviceId,
      status: mapCommandStatus(command.status),
      detail: command.result?.detail ?? null,
      updatedAt: command.updatedAt.toISOString(),
    };
  }
}
