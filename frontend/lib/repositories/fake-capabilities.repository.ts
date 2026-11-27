import type { Capabilities } from "@/lib/entities";
import type { CapabilitiesRepository } from "./capabilities.repository";

/** In-memory adapter for tests. */
export class FakeCapabilitiesRepository implements CapabilitiesRepository {
  async get(): Promise<Capabilities> {
    return { apiVersion: "1", variants: ["find-and-guide"] };
  }
}
