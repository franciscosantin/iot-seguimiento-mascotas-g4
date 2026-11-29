import { AppError, type AppErrorKind } from "@/lib/domain/entities";

/** User-facing copy lives here; backend details never reach the UI. */
const messages: Record<AppErrorKind, string> = {
  unauthorized: "Iniciá sesión nuevamente para continuar.",
  forbidden: "No tenés permiso para ver esta información.",
  "not-found": "No encontramos lo que buscabas.",
  "pet-not-found": "No encontramos esa mascota.",
  "command-not-found": "No encontramos esa solicitud.",
  "device-not-found": "No encontramos ese collar.",
  "pet-without-device": "Esta mascota todavía no tiene un collar vinculado.",
  "device-already-linked": "Ese collar ya está vinculado a otra mascota.",
  "pet-already-has-device": "Esta mascota ya tiene un collar vinculado.",
  "pairing-code-expired": "El código venció. Generá uno nuevo para seguir.",
  "invalid-credentials": "El correo o la contraseña son incorrectos.",
  "email-already-registered": "Ese correo ya está registrado.",
  "invalid-input": "Revisá los datos ingresados e intentá nuevamente.",
  "invalid-response": "La respuesta del servidor no tenía el formato esperado.",
  conflict: "No se pudo completar la acción. Volvé a intentarlo.",
  "no-linked-devices": "Vinculá un collar para usar esta función.",
  "rate-limited": "Hiciste muchos intentos seguidos. Esperá un momento y volvé a probar.",
  "upstream-unavailable": "No pudimos completar la solicitud. Intentá de nuevo en unos instantes.",
  unexpected: "Ocurrió un problema. Intentá de nuevo.",
};

export function errorMessage(error: unknown): string {
  if (error instanceof AppError) {
    return messages[error.kind];
  }
  return messages.unexpected;
}

/** Ovenbird SDK errors only carry internal text (`Ovenbird 403`, `stream 403`). */
export function deviceStatusErrorMessage(error: unknown): string {
  return error ? messages["upstream-unavailable"] : messages.unexpected;
}

const commandDetailMessages: Record<string, string> = {
  no_response: "El collar no respondió a tiempo.",
  busy: "El collar estaba ocupado. Volvé a intentarlo.",
  unsupported: "Este collar no admite esa duración.",
  invalid_param: "La duración solicitada no es válida.",
};

/** Backend detail codes become user copy; unknown values are not shown raw. */
export function commandDetailMessage(detail: string | null | undefined): string | null {
  if (!detail) return null;
  return commandDetailMessages[detail] ?? null;
}
