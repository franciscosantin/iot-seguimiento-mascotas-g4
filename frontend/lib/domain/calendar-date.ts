/** Calendar dates (birth dates) are not instants: they must not shift with the timezone. */

const DISPLAY_DATE = /^(\d{2})\/(\d{2})\/(\d{4})$/;
const WIRE_DATE = /^(\d{4})-(\d{2})-(\d{2})$/;

function calendarDate(year: number, month: number, day: number): Date | null {
  const date = new Date(Date.UTC(year, month - 1, day));
  date.setUTCFullYear(year);
  const matches =
    date.getUTCFullYear() === year &&
    date.getUTCMonth() === month - 1 &&
    date.getUTCDate() === day;
  return matches ? date : null;
}

/** Accepts both the UI format (`dd/mm/yyyy`) and the wire format (`yyyy-mm-dd`). */
export function parseCalendarDate(value: string): Date | null {
  const input = value.trim();
  const display = DISPLAY_DATE.exec(input);
  if (display) {
    return calendarDate(Number(display[3]), Number(display[2]), Number(display[1]));
  }
  const wire = WIRE_DATE.exec(input);
  if (wire) {
    return calendarDate(Number(wire[1]), Number(wire[2]), Number(wire[3]));
  }
  return null;
}

export function isValidCalendarDate(value: string): boolean {
  return parseCalendarDate(value) !== null;
}

export function formatCalendarDate(date: Date | null): string {
  if (!date || Number.isNaN(date.getTime())) return "";
  const day = String(date.getUTCDate()).padStart(2, "0");
  const month = String(date.getUTCMonth() + 1).padStart(2, "0");
  return `${day}/${month}/${date.getUTCFullYear()}`;
}

export function formatWireDate(date: Date): string {
  const month = String(date.getUTCMonth() + 1).padStart(2, "0");
  const day = String(date.getUTCDate()).padStart(2, "0");
  return `${date.getUTCFullYear()}-${month}-${day}`;
}

/** Converts the UI value back to the `yyyy-mm-dd` string expected by the API. */
export function toWireDateInput(value: string): string | undefined {
  const date = parseCalendarDate(value);
  return date ? formatWireDate(date) : undefined;
}
