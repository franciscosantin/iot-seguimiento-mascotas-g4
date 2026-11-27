import type { CapabilitiesDto } from "@/lib/dto";
import type { Capabilities } from "@/lib/entities";
import { apiFetch } from "@/lib/http-client";
import { toCapabilities } from "@/lib/mappers";
import type { CapabilitiesRepository } from "./capabilities.repository";

export class HttpCapabilitiesRepository implements CapabilitiesRepository {
  async get(): Promise<Capabilities> {
    return toCapabilities(await apiFetch<CapabilitiesDto>("/capabilities"));
  }
}
