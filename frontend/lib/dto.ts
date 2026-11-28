import { z } from "zod";

/** Wire types for /api/v1. These mirror the backend contract and never leave the data layer. */

const dateTime = z.iso.datetime({ offset: true });

export const tokenTypeSchema = z.literal("Bearer");
export type TokenType = z.infer<typeof tokenTypeSchema>;

export const speciesSchema = z.enum(["dog", "cat", "other"]);
export type Species = z.infer<typeof speciesSchema>;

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

export const userDtoSchema = z.object({
  id: z.string(),
  email: z.email(),
  name: z.string(),
  phone: z.string().nullish(),
});
export type UserDto = z.infer<typeof userDtoSchema>;

export const authTokenDtoSchema = z.object({
  accessToken: z.string(),
  tokenType: tokenTypeSchema,
  expiresIn: z.number().int().nonnegative(),
  refreshToken: z.string().optional(),
  user: userDtoSchema.optional(),
});
export type AuthTokenDto = z.infer<typeof authTokenDtoSchema>;

/** Browser-safe auth response. The JWT stays in an httpOnly cookie. */
export const sessionDtoSchema = z.object({
  tokenType: tokenTypeSchema,
  expiresIn: z.number().int().nonnegative(),
  user: userDtoSchema.nullish(),
});
export type SessionDto = z.infer<typeof sessionDtoSchema>;

export const petDtoSchema = z.object({
  id: z.string(),
  name: z.string(),
  species: speciesSchema,
  breed: z.string().nullish(),
  birthDate: z.iso.date().nullish(),
  photoUrl: z.string().nullish(),
  deviceId: z.string().nullable(),
  createdAt: dateTime,
  updatedAt: dateTime,
});
export type PetDto = z.infer<typeof petDtoSchema>;

export const deviceDtoSchema = z.object({
  deviceId: z.string(),
  name: z.string(),
  productId: z.string(),
  online: z.boolean(),
  lastSeenAt: dateTime.nullable(),
  petId: z.string().nullable(),
});
export type DeviceDto = z.infer<typeof deviceDtoSchema>;

export const capabilitiesDtoSchema = z.object({
  apiVersion: z.string(),
  variants: z.array(z.string()),
});
export type CapabilitiesDto = z.infer<typeof capabilitiesDtoSchema>;

export const embedTokenDtoSchema = z.object({
  token: z.string(),
  expiresAt: dateTime,
});
export type EmbedTokenDto = z.infer<typeof embedTokenDtoSchema>;

export const pairingCodeDtoSchema = z.object({
  code: z.string(),
  expiresAt: dateTime,
});
export type PairingCodeDto = z.infer<typeof pairingCodeDtoSchema>;

export const findMeCommandDtoSchema = z.object({
  commandId: z.string(),
  petId: z.string(),
  deviceId: z.string(),
  durationS: z.number().int().min(0).max(60),
  status: z.enum(["pending", "acked"]),
  createdAt: dateTime,
  expiresAt: dateTime,
});
export type FindMeCommandDto = z.infer<typeof findMeCommandDtoSchema>;

export const commandStatusDtoSchema = z.object({
  commandId: z.string(),
  petId: z.string(),
  deviceId: z.string(),
  status: z.enum(["pending", "acked", "failed", "expired"]),
  detail: z.string().nullable(),
  updatedAt: dateTime,
  expiresAt: dateTime.nullish(),
});
export type CommandStatusDto = z.infer<typeof commandStatusDtoSchema>;

export const problemDtoSchema = z.object({
  type: z.string(),
  title: z.string(),
  status: z.number().int(),
  detail: z.string(),
  code: z.string(),
  errors: z.array(z.object({ field: z.string(), message: z.string() })).optional(),
});
export type ProblemDto = z.infer<typeof problemDtoSchema>;

export const paginationMetaSchema = z.object({
  page: z.number().int().min(1),
  limit: z.number().int().min(1),
  total: z.number().int().min(0),
});

const paginatedDtoSchema = <T extends z.ZodTypeAny>(item: T) =>
  z.object({ data: z.array(item), meta: paginationMetaSchema.optional() });

export const petListDtoSchema = paginatedDtoSchema(petDtoSchema);
export type PetListDto = z.infer<typeof petListDtoSchema>;

export const deviceListDtoSchema = paginatedDtoSchema(deviceDtoSchema);
export type DeviceListDto = z.infer<typeof deviceListDtoSchema>;

export type PaginatedDto<T> = { data: T[]; meta?: z.infer<typeof paginationMetaSchema> };

/** Void endpoints (204) still go through the same parser. */
export const emptyResponseSchema = z.undefined();
