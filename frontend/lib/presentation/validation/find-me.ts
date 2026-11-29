import { z } from "zod";

export const findMeSchema = z.object({
  durationS: z
    .coerce.number()
    .int("La duración debe ser un número entero")
    .min(0, "La duración mínima es 0 segundos")
    .max(60, "La duración máxima es 60 segundos"),
});

export type FindMeValues = z.infer<typeof findMeSchema>;

export const initialFindMeValues: FindMeValues = { durationS: 10 };
