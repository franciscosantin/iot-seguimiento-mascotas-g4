import { z } from "zod";
import type { Pet } from "@/lib/entities";

export const petSchema = z.object({
  name: z.string().trim().min(1, "El nombre es obligatorio"),
  species: z.enum(["dog", "cat", "other"]),
  breed: z.string().trim().optional(),
  birthDate: z.string().trim().optional(),
  photoUrl: z.url("Ingresá una URL válida").optional().or(z.literal("")),
});

export type PetValues = z.infer<typeof petSchema>;

export function toPetValues(pet: Pet): PetValues {
  return {
    name: pet.name,
    species: pet.species,
    breed: pet.breed ?? "",
    birthDate: pet.birthDate ? pet.birthDate.toISOString().slice(0, 10) : "",
    photoUrl: pet.photoUrl ?? "",
  };
}
