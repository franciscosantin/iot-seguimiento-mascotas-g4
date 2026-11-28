import type { EmbedToken } from "@/lib/entities";
import type { EmbedTokenRepository } from "@/lib/ports/repositories";

export function createEmbedTokenUseCases(port: EmbedTokenRepository) {
  return {
    get: (): Promise<EmbedToken> => port.get(),
  };
}
