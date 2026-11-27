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
}

export interface Paginated<T> {
  data: T[];
  meta: { page: number; limit: number; total: number };
}

export interface ApiErrorDetails {
  status: number;
  code: string;
  title: string;
  detail: string;
  errors?: Array<{ field: string; message: string }>;
}

export class ApiError extends Error {
  readonly status: number;
  readonly code: string;
  readonly title: string;
  readonly detail: string;
  readonly errors?: Array<{ field: string; message: string }>;

  constructor(details: ApiErrorDetails) {
    super(details.detail || details.title);
    this.name = "ApiError";
    this.status = details.status;
    this.code = details.code;
    this.title = details.title;
    this.detail = details.detail;
    this.errors = details.errors;
  }
}
