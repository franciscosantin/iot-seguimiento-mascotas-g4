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
import { parseCalendarDate } from "./calendar-date";
import {
  AppError,
  type AppErrorKind,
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

function toBirthDateOrNull(value: string | null | undefined): Date | null {
  if (value == null) return null;
  return parseCalendarDate(value) ?? new Date(value);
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
    birthDate: toBirthDateOrNull(dto.birthDate),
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

const errorKindByCode: Record<string, AppErrorKind> = {
  INVALID_CREDENTIALS: "invalid-credentials",
  EMAIL_ALREADY_EXISTS: "email-already-registered",
  EMAIL_TAKEN: "email-already-registered",
  PET_NOT_FOUND: "pet-not-found",
  COMMAND_NOT_FOUND: "command-not-found",
  DEVICE_NOT_FOUND: "device-not-found",
  PET_WITHOUT_DEVICE: "pet-without-device",
  DEVICE_ALREADY_LINKED: "device-already-linked",
  PET_ALREADY_HAS_DEVICE: "pet-already-has-device",
  PAIRING_CODE_EXPIRED: "pairing-code-expired",
  NO_LINKED_DEVICES: "no-linked-devices",
  INVALID_AUTH_RESPONSE: "unexpected",
  BACKEND_UNAVAILABLE: "upstream-unavailable",
};

function errorKindFromStatus(status: number): AppErrorKind {
  if (status === 401) return "unauthorized";
  if (status === 403) return "forbidden";
  if (status === 404) return "not-found";
  if (status === 409) return "conflict";
  if (status === 400 || status === 422) return "invalid-input";
  if (status === 429) return "rate-limited";
  if (status >= 502 && status <= 504) return "upstream-unavailable";
  return "unexpected";
}

/** Translates an RFC 9457 body into an app-owned kind; nothing wire-specific escapes. */
export function toAppError(payload: unknown, status: number): AppError {
  const problem = isProblemDto(payload) ? payload : null;
  const kind =
    (problem?.code ? errorKindByCode[problem.code] : undefined) ??
    errorKindFromStatus(problem?.status ?? status);
  return new AppError(kind);
}
