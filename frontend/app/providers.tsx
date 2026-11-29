"use client";

import { QueryClient, QueryClientProvider } from "@tanstack/react-query";
import { useState, type ReactNode } from "react";
import { useCases } from "@/lib/infrastructure/container";
import { UseCasesProvider } from "@/lib/presentation/use-cases-context";

export function Providers({ children }: { children: ReactNode }) {
  const [queryClient] = useState(
    () =>
      new QueryClient({
        defaultOptions: {
          queries: {
            retry: false,
            refetchOnWindowFocus: false,
          },
        },
      }),
  );

  return (
    <UseCasesProvider useCases={useCases}>
      <QueryClientProvider client={queryClient}>{children}</QueryClientProvider>
    </UseCasesProvider>
  );
}
