import type { EmbedToken } from "@/lib/domain/entities";
import type { EmbedTokenRepository } from "@/lib/domain/ports/repositories";

export function createEmbedTokenUseCases(port: EmbedTokenRepository) {
  return {
    get: (): Promise<EmbedToken> => port.get(),
  };
}
