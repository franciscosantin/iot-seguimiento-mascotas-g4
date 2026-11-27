import { ApiError } from "@/lib/entities";

export function errorMessage(error: unknown): string {
  if (error instanceof ApiError) {
    return error.detail || error.title;
  }
  return "Ocurrió un error. Intentá de nuevo.";
}
