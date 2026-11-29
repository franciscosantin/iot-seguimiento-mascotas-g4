/** App-owned types. Components and use cases only see these, never DTOs. */

export type TokenType = "Bearer";
export type Species = "dog" | "cat" | "other";

export interface AuthSession {
  tokenType: TokenType;
  expiresIn: number;
  user?: User;
}

export interface User {
  id: string;
  email: string;
  name: string;
  phone?: string | null;
}

export interface Pet {
  id: string;
  name: string;
  species: Species;
  breed: string | null;
  birthDate: Date | null;
  photoUrl: string | null;
  deviceId: string | null;
  createdAt: Date;
  updatedAt: Date;
}

export interface Device {
  deviceId: string;
  name: string;
  productId: string;
  online: boolean;
  lastSeenAt: Date | null;
  petId: string | null;
}

export interface Capabilities {
  apiVersion: string;
  variants: readonly string[];
}

export interface EmbedToken {
  token: string;
  expiresAt: Date;
}

export interface PairingCode {
  code: string;
  expiresAt: Date;
}

export interface DeviceStatus {
  deviceId: string;
  online: boolean;
  batteryPct: number | null;
  lastSeenAt: Date | null;
  location: { lat: number; lon: number } | null;
}

export interface FindMeCommand {
  commandId: string;
  petId: string;
  deviceId: string;
  durationS: number;
  status: "pending" | "acked";
  createdAt: Date;
  expiresAt: Date;
}

export interface CommandStatus {
  commandId: string;
  petId: string;
  deviceId: string;
  status: "pending" | "acked" | "failed" | "expired";
  detail: string | null;
  updatedAt: Date;
  expiresAt?: Date;
}

export interface Paginated<T> {
  data: T[];
  meta: { page: number; limit: number; total: number };
}

/** App-owned inputs accepted by use cases. Wire DTOs stay in the data layer. */
export interface LoginInput {
  email: string;
  password: string;
}

export interface RegisterInput extends LoginInput {
  name: string;
  phone?: string;
}

export interface ListPetsParams {
  page?: number;
  limit?: number;
}

export interface CreatePetInput {
  name: string;
  species: Species;
  breed?: string;
  birthDate?: string;
  photoUrl?: string;
}

export interface UpdatePetInput {
  name?: string;
  species?: Species;
  breed?: string | null;
  birthDate?: string | null;
  photoUrl?: string | null;
}

export interface ListDevicesParams {
  page?: number;
  limit?: number;
}

/** Semantic error kinds. HTTP statuses and backend codes stop at the data layer. */
export type AppErrorKind =
  | "unauthorized"
  | "forbidden"
  | "not-found"
  | "pet-not-found"
  | "command-not-found"
  | "device-not-found"
  | "pet-without-device"
  | "device-already-linked"
  | "pet-already-has-device"
  | "pairing-code-expired"
  | "invalid-credentials"
  | "email-already-registered"
  | "invalid-input"
  | "invalid-response"
  | "conflict"
  | "no-linked-devices"
  | "rate-limited"
  | "upstream-unavailable"
  | "unexpected";

export class AppError extends Error {
  readonly kind: AppErrorKind;

  constructor(kind: AppErrorKind) {
    super(kind);
    this.name = "AppError";
    this.kind = kind;
  }
}
