import { formatCalendarDate } from "@/lib/domain/calendar-date";
import type { Species } from "@/lib/domain/entities";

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

/** Birth dates are calendar dates; format them without timezone conversion. */
export function formatBirthDate(date: Date | null): string {
  return formatCalendarDate(date) || "—";
}
