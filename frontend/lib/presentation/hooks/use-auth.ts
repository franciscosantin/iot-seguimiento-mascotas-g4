"use client";

import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import type { LoginInput, RegisterInput } from "@/lib/domain/entities";
import { useUseCases } from "@/lib/presentation/use-cases-context";

const ME_QUERY_KEY = ["auth", "me"] as const;

export function useMe() {
  const { auth } = useUseCases();
  return useQuery({
    queryKey: ME_QUERY_KEY,
    queryFn: () => auth.me(),
    retry: false,
  });
}

export function useLogin() {
  const { auth } = useUseCases();
  const queryClient = useQueryClient();

  return useMutation({
    mutationFn: (input: LoginInput) => auth.login(input),
    onSuccess: (session) => {
      queryClient.removeQueries();
      if (session.user) {
        queryClient.setQueryData(ME_QUERY_KEY, session.user);
      }
    },
  });
}

export function useRegister() {
  const { auth } = useUseCases();
  const queryClient = useQueryClient();

  return useMutation({
    mutationFn: (input: RegisterInput) => auth.register(input),
    onSuccess: (session) => {
      queryClient.removeQueries();
      if (session.user) {
        queryClient.setQueryData(ME_QUERY_KEY, session.user);
      }
    },
  });
}

export function useLogout() {
  const { auth } = useUseCases();
  const queryClient = useQueryClient();

  return useMutation({
    mutationFn: () => auth.logout(),
    onSuccess: () => {
      queryClient.removeQueries();
    },
  });
}
