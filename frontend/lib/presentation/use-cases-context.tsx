"use client";

import { createContext, useContext, type ReactNode } from "react";
import type { UseCases } from "@/lib/domain/use-cases";

const UseCasesContext = createContext<UseCases | null>(null);

/** Bootstrap injects the composition root; hooks only see use cases. */
export function UseCasesProvider({
  children,
  useCases,
}: {
  children: ReactNode;
  useCases: UseCases;
}) {
  return <UseCasesContext.Provider value={useCases}>{children}</UseCasesContext.Provider>;
}

export function useUseCases(): UseCases {
  const value = useContext(UseCasesContext);
  if (!value) throw new Error("UseCasesProvider is missing");
  return value;
}
