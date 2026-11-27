import type { EmbedToken } from "@/lib/entities";

/** Port for the short-lived Ovenbird embed token issued by our backend. */
export interface EmbedTokenRepository {
  get(): Promise<EmbedToken>;
}
