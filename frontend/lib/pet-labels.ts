import type { Species } from "@/lib/entities";

export function speciesLabel(species: Species): string {
  switch (species) {
    case "dog":
      return "Perro";
    case "cat":
      return "Gato";
    default:
      return "Otro";
  }
}

export function formatDate(date: Date | null): string {
  if (!date) return "—";
  return new Intl.DateTimeFormat("es-AR", { dateStyle: "medium" }).format(date);
}
