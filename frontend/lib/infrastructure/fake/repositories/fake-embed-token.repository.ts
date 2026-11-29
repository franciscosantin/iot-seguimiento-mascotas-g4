import type { EmbedToken } from "@/lib/domain/entities";
import type { EmbedTokenRepository } from "@/lib/domain/ports/repositories";

/** In-memory adapter for tests. */
export class FakeEmbedTokenRepository implements EmbedTokenRepository {
  async get(): Promise<EmbedToken> {
    return {
      token: "fake-embed-token",
      expiresAt: new Date(Date.now() + 600_000),
    };
  }
}
