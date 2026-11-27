import { ApiError } from "@/lib/entities";

export function authErrorMessage(error: unknown): string {
  if (error instanceof ApiError) {
    switch (error.code) {
      case "INVALID_CREDENTIALS":
        return "El correo o la contraseña son incorrectos.";
      case "EMAIL_ALREADY_EXISTS":
      case "EMAIL_TAKEN":
        return "Ese correo ya está registrado.";
      default:
        return error.detail || error.title;
    }
  }
  return "Ocurrió un error. Intentá de nuevo.";
}
