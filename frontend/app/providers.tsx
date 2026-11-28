"use client";

import { QueryClient, QueryClientProvider } from "@tanstack/react-query";
import { useState, type ReactNode } from "react";
import { UseCasesProvider } from "@/lib/use-cases-context";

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
    <UseCasesProvider>
      <QueryClientProvider client={queryClient}>{children}</QueryClientProvider>
    </UseCasesProvider>
  );
}
