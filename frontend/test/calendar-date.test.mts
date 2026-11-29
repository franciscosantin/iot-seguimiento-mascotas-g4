import assert from "node:assert/strict";
import test from "node:test";
import {
  formatCalendarDate,
  formatWireDate,
  isValidCalendarDate,
  parseCalendarDate,
  toWireDateInput,
} from "@/lib/domain/calendar-date";
import { formatBirthDate, formatDate } from "@/lib/presentation/pet-labels";

test("calendar dates accept both UI and wire formats", () => {
  assert.equal(
    parseCalendarDate("01/02/2021")?.toISOString(),
    new Date(Date.UTC(2021, 1, 1)).toISOString(),
  );
  assert.equal(
    parseCalendarDate("2021-02-01")?.toISOString(),
    new Date(Date.UTC(2021, 1, 1)).toISOString(),
  );
  assert.equal(isValidCalendarDate("29/02/2024"), true);
  assert.equal(isValidCalendarDate(" 31/12/2020 "), true);
});

test("invalid and impossible calendar dates are rejected", () => {
  for (const value of ["1/2/2021", "01-02-2021", "31/04/2021", "29/02/2023", "", "not-a-date"]) {
    assert.equal(parseCalendarDate(value), null, `unexpectedly accepted: ${value}`);
    assert.equal(isValidCalendarDate(value), false);
  }
});

test("calendar dates format without a timezone shift", () => {
  const utcInstant = new Date(Date.UTC(2020, 0, 1, 23, 30, 0));
  assert.equal(formatCalendarDate(utcInstant), "01/01/2020");
  assert.equal(formatCalendarDate(null), "");
  assert.equal(formatBirthDate(parseCalendarDate("01/02/2021")), "01/02/2021");
  assert.equal(formatDate(null), "—");
});

test("UI dates convert back to the yyyy-mm-dd wire format", () => {
  assert.equal(toWireDateInput("01/02/2021"), "2021-02-01");
  assert.equal(toWireDateInput("29/02/2024"), "2024-02-29");
  assert.equal(toWireDateInput("29/02/2023"), undefined);
  assert.equal(formatWireDate(new Date(Date.UTC(2021, 1, 1))), "2021-02-01");
});
