import type { Capabilities } from "@/lib/entities";

export interface CapabilitiesRepository {
  get(): Promise<Capabilities>;
}
