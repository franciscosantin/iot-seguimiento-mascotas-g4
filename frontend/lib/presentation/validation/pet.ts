import { z } from "zod";
import { formatCalendarDate, isValidCalendarDate } from "@/lib/domain/calendar-date";
import type { Pet } from "@/lib/domain/entities";

export const petSchema = z.object({
  name: z.string().trim().min(1, "El nombre es obligatorio"),
  species: z.enum(["dog", "cat", "other"]),
  breed: z.string().trim().optional(),
  birthDate: z
    .string()
    .trim()
    .refine((value) => value === "" || isValidCalendarDate(value), {
      message: "Usá el formato dd/mm/yyyy (por ejemplo, 01/02/2021)",
    }),
  photoUrl: z.url("Ingresá una URL válida").optional().or(z.literal("")),
});

export type PetValues = z.infer<typeof petSchema>;

export function toPetValues(pet: Pet): PetValues {
  return {
    name: pet.name,
    species: pet.species,
    breed: pet.breed ?? "",
    birthDate: formatCalendarDate(pet.birthDate),
    photoUrl: pet.photoUrl ?? "",
  };
}
