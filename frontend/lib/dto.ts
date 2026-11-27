/** Wire types for /api/v1. These mirror the backend contract and never leave the data layer. */

export type TokenType = "Bearer";
export type Species = "dog" | "cat" | "other";

export interface RegisterRequestDto {
  email: string;
  password: string;
  name: string;
  phone?: string;
}

export interface LoginRequestDto {
  email: string;
  password: string;
}

export interface AuthTokenDto {
  accessToken: string;
  tokenType: TokenType;
  expiresIn: number;
  refreshToken?: string;
  user?: UserDto;
}

/** Browser-safe auth response. The JWT stays in an httpOnly cookie. */
export interface SessionDto {
  tokenType: TokenType;
  expiresIn: number;
  user?: UserDto;
}

export interface UserDto {
  id: string;
  email: string;
  name: string;
  phone?: string | null;
}

export interface PetDto {
  id: string;
  name: string;
  species: Species;
  breed?: string | null;
  birthDate?: string | null;
  photoUrl?: string | null;
  deviceId: string | null;
  createdAt: string;
  updatedAt: string;
}

export interface DeviceDto {
  deviceId: string;
  name: string;
  productId: string;
  online: boolean;
  lastSeenAt: string | null;
  petId: string | null;
}

export interface CapabilitiesDto {
  apiVersion: string;
  variants: string[];
}

export interface EmbedTokenDto {
  token: string;
  expiresAt: string;
}

export interface PairingCodeDto {
  code: string;
  expiresAt: string;
}

export interface FindMeCommandDto {
  commandId: string;
  petId: string;
  deviceId: string;
  durationS: number;
  status: "pending" | "acked";
  createdAt: string;
  expiresAt: string;
}

export interface CommandStatusDto {
  commandId: string;
  petId: string;
  deviceId: string;
  status: "pending" | "acked" | "failed" | "expired";
  detail: string | null;
  updatedAt: string;
}

export interface ProblemDto {
  type: string;
  title: string;
  status: number;
  detail: string;
  code: string;
  errors?: Array<{ field: string; message: string }>;
}

export interface PaginatedDto<T> {
  data: T[];
  meta: { page: number; limit: number; total: number };
}
