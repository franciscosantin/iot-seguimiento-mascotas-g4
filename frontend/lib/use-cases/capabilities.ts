import type { Capabilities } from "@/lib/entities";
import type { CapabilitiesRepository } from "@/lib/ports/repositories";

export function createCapabilitiesUseCases(port: CapabilitiesRepository) {
  return {
    get: (): Promise<Capabilities> => port.get(),
  };
}
