"use client";

import { useMutation } from "@tanstack/react-query";
import { useCallback, useState } from "react";
import { useUseCases } from "@/lib/presentation/use-cases-context";

/** The SDK receives a stable getter; fetch errors stay visible to the presentation layer. */
export function useEmbedToken() {
  const { embedToken } = useUseCases();
  const [attempt, setAttempt] = useState(0);
  const { mutateAsync, reset, error } = useMutation({
    mutationFn: () => embedToken.get(),
    retry: false,
  });

  const getToken = useCallback(async () => {
    const token = await mutateAsync();
    return token.token;
  }, [mutateAsync]);

  const retry = useCallback(() => {
    reset();
    setAttempt((value) => value + 1);
  }, [reset]);

  return { getToken, error, attempt, retry };
}
