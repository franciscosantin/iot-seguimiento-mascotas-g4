import { ApiError } from "@/lib/entities";
import { errorMessage } from "@/lib/error-message";

export function findMeErrorMessage(error: unknown): string {
  if (error instanceof ApiError) {
    switch (error.code) {
      case "PET_WITHOUT_DEVICE":
        return "Esta mascota no tiene un collar vinculado.";
      case "PET_NOT_FOUND":
        return "No se encontró la mascota.";
      case "COMMAND_NOT_FOUND":
        return "No se encontró el comando.";
    }
  }
  return errorMessage(error);
}
