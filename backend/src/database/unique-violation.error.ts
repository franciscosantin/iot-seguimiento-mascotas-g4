/** Lo lanzan los repositorios cuando la base rechaza un valor repetido (email, deviceId, code). */
export class UniqueViolationError extends Error {
  constructor() {
    super('Unique constraint violation');
  }
}

/** `true` si el error es la violación de unicidad que informa Prisma (código P2002). */
export function isUniqueViolation(error: unknown): boolean {
  return error instanceof Error && 'code' in error && error.code === 'P2002';
}
