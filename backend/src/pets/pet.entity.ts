import type { Pet } from '../generated/prisma/client.js';

/** Mascota tal como sale de la base (incluye `userId`, que la API no expone). */
export type PetEntity = Pet;
