import { capabilitiesDtoSchema } from "@/lib/infrastructure/http/dto";
import { AppError, type Capabilities } from "@/lib/domain/entities";
import { apiFetch } from "@/lib/infrastructure/http/http-client";
import { toCapabilities } from "@/lib/infrastructure/http/mappers";
import type { CapabilitiesRepository } from "@/lib/domain/ports/repositories";

export class HttpCapabilitiesRepository implements CapabilitiesRepository {
  async get(): Promise<Capabilities> {
    try {
      return toCapabilities(await apiFetch("/capabilities", capabilitiesDtoSchema));
    } catch (error) {
      // A backend without /capabilities means "base mode" by contract.
      if (error instanceof AppError && error.kind === "not-found") {
        return { apiVersion: "1", variants: [] };
      }
      throw error;
    }
  }
}
