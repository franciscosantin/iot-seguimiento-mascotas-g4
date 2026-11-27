/** The only place where wire data is translated into app data. Pure functions. */

import type {
  AuthTokenDto,
  CapabilitiesDto,
  CommandStatusDto,
  DeviceDto,
  EmbedTokenDto,
  FindMeCommandDto,
  PairingCodeDto,
  PetDto,
  ProblemDto,
  SessionDto,
  UserDto,
} from "./dto";
import {
  ApiError,
  type AuthSession,
  type Capabilities,
  type CommandStatus,
  type Device,
  type EmbedToken,
  type FindMeCommand,
  type PairingCode,
  type Pet,
  type User,
} from "./entities";

function toDate(value: string): Date {
  return new Date(value);
}

function toDateOrNull(value: string | null | undefined): Date | null {
  return value == null ? null : new Date(value);
}

export function toSessionDto(dto: AuthTokenDto): SessionDto {
  return { tokenType: dto.tokenType, expiresIn: dto.expiresIn, user: dto.user };
}

export function toAuthSession(dto: SessionDto): AuthSession {
  return {
    tokenType: dto.tokenType,
    expiresIn: dto.expiresIn,
    user: dto.user ? toUser(dto.user) : undefined,
  };
}

export function toUser(dto: UserDto): User {
  return {
    id: dto.id,
    email: dto.email,
    name: dto.name,
    phone: dto.phone ?? null,
  };
}

export function toPet(dto: PetDto): Pet {
  return {
    id: dto.id,
    name: dto.name,
    species: dto.species,
    breed: dto.breed ?? null,
    birthDate: toDateOrNull(dto.birthDate),
    photoUrl: dto.photoUrl ?? null,
    deviceId: dto.deviceId,
    createdAt: toDate(dto.createdAt),
    updatedAt: toDate(dto.updatedAt),
  };
}

export function toDevice(dto: DeviceDto): Device {
  return {
    deviceId: dto.deviceId,
    name: dto.name,
    productId: dto.productId,
    online: dto.online,
    lastSeenAt: toDateOrNull(dto.lastSeenAt),
    petId: dto.petId,
  };
}

export function toCapabilities(dto: CapabilitiesDto): Capabilities {
  return { apiVersion: dto.apiVersion, variants: [...dto.variants] };
}

export function toEmbedToken(dto: EmbedTokenDto): EmbedToken {
  return { token: dto.token, expiresAt: toDate(dto.expiresAt) };
}

export function toPairingCode(dto: PairingCodeDto): PairingCode {
  return { code: dto.code, expiresAt: toDate(dto.expiresAt) };
}

export function toFindMeCommand(dto: FindMeCommandDto): FindMeCommand {
  return {
    commandId: dto.commandId,
    petId: dto.petId,
    deviceId: dto.deviceId,
    durationS: dto.durationS,
    status: dto.status,
    createdAt: toDate(dto.createdAt),
    expiresAt: toDate(dto.expiresAt),
  };
}

export function toCommandStatus(dto: CommandStatusDto): CommandStatus {
  return {
    commandId: dto.commandId,
    petId: dto.petId,
    deviceId: dto.deviceId,
    status: dto.status,
    detail: dto.detail,
    updatedAt: toDate(dto.updatedAt),
  };
}

function isProblemDto(payload: unknown): payload is ProblemDto {
  return (
    typeof payload === "object" &&
    payload !== null &&
    "code" in payload &&
    "title" in payload &&
    "status" in payload
  );
}

export function toApiError(payload: unknown, status: number): ApiError {
  const problem = isProblemDto(payload) ? payload : null;
  return new ApiError({
    status: problem?.status ?? status,
    code: problem?.code ?? "UNEXPECTED_ERROR",
    title: problem?.title ?? "Request failed",
    detail: problem?.detail ?? "The request could not be completed.",
    errors: problem?.errors,
  });
}
