import { capabilitiesDtoSchema } from "@/lib/dto";
import { AppError, type Capabilities } from "@/lib/entities";
import { apiFetch } from "@/lib/http-client";
import { toCapabilities } from "@/lib/mappers";
import type { CapabilitiesRepository } from "./capabilities.repository";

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
