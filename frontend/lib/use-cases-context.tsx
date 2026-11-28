"use client";

import { createContext, useContext, type ReactNode } from "react";
import type { UseCases } from "@/lib/use-cases";
import { useCases } from "@/lib/container";

const UseCasesContext = createContext<UseCases | null>(null);

/** Bridges the composition root into React without exposing adapters to hooks. */
export function UseCasesProvider({ children }: { children: ReactNode }) {
  return <UseCasesContext.Provider value={useCases}>{children}</UseCasesContext.Provider>;
}

export function useUseCases(): UseCases {
  const value = useContext(UseCasesContext);
  if (!value) throw new Error("UseCasesProvider is missing");
  return value;
}
