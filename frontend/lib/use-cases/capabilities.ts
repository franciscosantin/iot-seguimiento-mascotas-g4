import type { Capabilities } from "@/lib/entities";
import type { CapabilitiesRepository } from "@/lib/repositories/capabilities.repository";

export function createCapabilitiesUseCases(port: CapabilitiesRepository) {
  return {
    get: (): Promise<Capabilities> => port.get(),
  };
}
