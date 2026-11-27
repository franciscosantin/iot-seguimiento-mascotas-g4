"use client";

import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import { authRepository } from "@/lib/container";
import type { LoginInput, RegisterInput } from "@/lib/repositories/auth.repository";

const ME_QUERY_KEY = ["auth", "me"] as const;

export function useMe() {
  return useQuery({
    queryKey: ME_QUERY_KEY,
    queryFn: () => authRepository.me(),
    retry: false,
  });
}

export function useLogin() {
  const queryClient = useQueryClient();

  return useMutation({
    mutationFn: (input: LoginInput) => authRepository.login(input),
    onSuccess: (session) => {
      if (session.user) {
        queryClient.setQueryData(ME_QUERY_KEY, session.user);
      }
      queryClient.invalidateQueries({ queryKey: ME_QUERY_KEY });
    },
  });
}

export function useRegister() {
  const queryClient = useQueryClient();

  return useMutation({
    mutationFn: (input: RegisterInput) => authRepository.register(input),
    onSuccess: (session) => {
      if (session.user) {
        queryClient.setQueryData(ME_QUERY_KEY, session.user);
      }
      queryClient.invalidateQueries({ queryKey: ME_QUERY_KEY });
    },
  });
}

export function useLogout() {
  const queryClient = useQueryClient();

  return useMutation({
    mutationFn: () => authRepository.logout(),
    onSuccess: () => {
      queryClient.removeQueries({ queryKey: ME_QUERY_KEY });
    },
  });
}
