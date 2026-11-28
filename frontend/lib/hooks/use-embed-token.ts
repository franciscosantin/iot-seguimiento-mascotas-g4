"use client";

import { useCallback } from "react";
import { embedTokenRepository } from "@/lib/container";
import { createEmbedTokenUseCases } from "@/lib/use-cases/embed-token";

const embedTokenUseCases = createEmbedTokenUseCases(embedTokenRepository);

/** Stable getter for @ovenbird/react; the token fetch stays behind the use case. */
export function useEmbedToken() {
  return useCallback(async () => (await embedTokenUseCases.get()).token, []);
}
