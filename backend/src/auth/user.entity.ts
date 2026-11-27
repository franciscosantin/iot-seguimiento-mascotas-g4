import type { User } from '../generated/prisma/client.js';

/** Usuario tal como sale de la base (incluye `passwordHash`). */
export type UserEntity = User;
