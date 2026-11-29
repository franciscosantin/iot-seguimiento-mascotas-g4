import { embedTokenDtoSchema } from "@/lib/infrastructure/http/dto";
import type { EmbedToken } from "@/lib/domain/entities";
import { apiFetch } from "@/lib/infrastructure/http/http-client";
import { toEmbedToken } from "@/lib/infrastructure/http/mappers";
import type { EmbedTokenRepository } from "@/lib/domain/ports/repositories";

export class HttpEmbedTokenRepository implements EmbedTokenRepository {
  async get(): Promise<EmbedToken> {
    const dto = await apiFetch("/embed-token", embedTokenDtoSchema, { method: "POST" });
    return toEmbedToken(dto);
  }
}
