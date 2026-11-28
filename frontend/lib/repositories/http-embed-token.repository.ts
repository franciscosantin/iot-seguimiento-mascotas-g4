import { embedTokenDtoSchema } from "@/lib/dto";
import type { EmbedToken } from "@/lib/entities";
import { apiFetch } from "@/lib/http-client";
import { toEmbedToken } from "@/lib/mappers";
import type { EmbedTokenRepository } from "@/lib/ports/repositories";

export class HttpEmbedTokenRepository implements EmbedTokenRepository {
  async get(): Promise<EmbedToken> {
    const dto = await apiFetch("/embed-token", embedTokenDtoSchema, { method: "POST" });
    return toEmbedToken(dto);
  }
}
