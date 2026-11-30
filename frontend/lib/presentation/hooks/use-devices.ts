"use client";

import { useInfiniteQuery, useMutation, useQueryClient } from "@tanstack/react-query";
import { useUseCases } from "@/lib/presentation/use-cases-context";
import { PETS_LIST_KEY, petKey } from "./use-pets";

const DEVICES_KEY = ["devices"] as const;

export function usePairingCode() {
  const { devices } = useUseCases();
  return useMutation({
    mutationFn: (label?: string) => devices.createCode(label),
  });
}

export function useInfiniteDevices(enabled: boolean, limit = 20) {
  const { devices } = useUseCases();
  return useInfiniteQuery({
    queryKey: [...DEVICES_KEY, "infinite", limit] as const,
    queryFn: ({ pageParam }) => devices.list({ page: pageParam, limit }),
    initialPageParam: 1,
    getNextPageParam: (lastPage, allPages) =>
      allPages.length * lastPage.meta.limit < lastPage.meta.total
        ? allPages.length + 1
        : undefined,
    enabled,
    retry: false,
  });
}

export function useLinkDevice(petId: string, onLinked?: () => void) {
  const { devices } = useUseCases();
  const queryClient = useQueryClient();

  return useMutation({
    mutationFn: (deviceId: string) => devices.link(petId, deviceId),
    onSuccess: (pet) => {
      onLinked?.();
      queryClient.setQueryData(petKey(petId), pet);
      queryClient.invalidateQueries({ queryKey: PETS_LIST_KEY, refetchType: "all" });
      queryClient.invalidateQueries({ queryKey: DEVICES_KEY, refetchType: "all" });
    },
  });
}

export function useUnlinkDevice(petId: string) {
  const { devices } = useUseCases();
  const queryClient = useQueryClient();

  return useMutation({
    mutationFn: () => devices.unlink(petId),
    onSuccess: () => {
      queryClient.invalidateQueries({ queryKey: petKey(petId), refetchType: "all" });
      queryClient.invalidateQueries({ queryKey: PETS_LIST_KEY, refetchType: "all" });
      queryClient.invalidateQueries({ queryKey: DEVICES_KEY, refetchType: "all" });
    },
  });
}
