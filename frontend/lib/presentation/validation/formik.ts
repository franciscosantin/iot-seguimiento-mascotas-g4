import type { FormikErrors } from "formik";
import type { ZodError } from "zod";

export function toFormikErrors<T extends Record<string, unknown>>(
  error: ZodError,
): FormikErrors<T> {
  const errors: Record<string, string> = {};
  for (const issue of error.issues) {
    const field = issue.path[0];
    if (typeof field === "string" && !(field in errors)) {
      errors[field] = issue.message;
    }
  }
  return errors as FormikErrors<T>;
}
