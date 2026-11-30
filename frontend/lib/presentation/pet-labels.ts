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

export const telemetryDateTimeOptions: Intl.DateTimeFormatOptions = {
  day: "2-digit",
  month: "short",
  year: "numeric",
  hour: "2-digit",
  minute: "2-digit",
  second: "2-digit",
  hourCycle: "h23",
};

/** Telemetry timestamps use the browser's local zone and show its name and offset. */
export function formatDateTime(date: Date | null): string {
  if (!date) return "—";
  const zonePart = (timeZoneName: "short" | "shortOffset") =>
    new Intl.DateTimeFormat("es-AR", { ...telemetryDateTimeOptions, timeZoneName })
      .formatToParts(date)
      .find((part) => part.type === "timeZoneName")?.value ?? "";

  return `${new Intl.DateTimeFormat("es-AR", telemetryDateTimeOptions).format(date)} ${zonePart("short")} (${zonePart("shortOffset")})`;
}

/** Birth dates are calendar dates; format them without timezone conversion. */
export function formatBirthDate(date: Date | null): string {
  return formatCalendarDate(date) || "—";
}
