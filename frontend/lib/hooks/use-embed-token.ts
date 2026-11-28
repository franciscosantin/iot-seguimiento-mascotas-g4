"use client";

import { useCallback } from "react";
import { useUseCases } from "@/lib/use-cases-context";

/** Stable getter for @ovenbird/react; the token fetch stays behind the use case. */
export function useEmbedToken() {
  const { embedToken } = useUseCases();
  return useCallback(async () => (await embedToken.get()).token, [embedToken]);
}
