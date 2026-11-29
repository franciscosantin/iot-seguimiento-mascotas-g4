import type { Capabilities } from "@/lib/domain/entities";
import type { CapabilitiesRepository } from "@/lib/domain/ports/repositories";

export function createCapabilitiesUseCases(port: CapabilitiesRepository) {
  return {
    get: (): Promise<Capabilities> => port.get(),
  };
}
