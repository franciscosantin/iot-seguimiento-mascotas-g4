import type { EmbedToken } from "@/lib/entities";
import type { EmbedTokenRepository } from "@/lib/repositories/embed-token.repository";

export function createEmbedTokenUseCases(port: EmbedTokenRepository) {
  return {
    get: (): Promise<EmbedToken> => port.get(),
  };
}
