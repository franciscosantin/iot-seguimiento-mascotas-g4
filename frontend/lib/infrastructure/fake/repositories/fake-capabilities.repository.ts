import type { Capabilities } from "@/lib/domain/entities";
import type { CapabilitiesRepository } from "@/lib/domain/ports/repositories";

/** In-memory adapter for tests. */
export class FakeCapabilitiesRepository implements CapabilitiesRepository {
  async get(): Promise<Capabilities> {
    return { apiVersion: "1", variants: ["find-and-guide"] };
  }
}
