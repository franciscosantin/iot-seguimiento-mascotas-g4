"use client";

import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import { useUseCases } from "@/lib/use-cases-context";
import { PETS_LIST_KEY, petKey } from "./use-pets";

const DEVICES_KEY = ["devices"] as const;

export function usePairingCode() {
  const { devices } = useUseCases();
  return useMutation({
    mutationFn: (label?: string) => devices.createCode(label),
  });
}

export function useDevices(enabled: boolean) {
  const { devices } = useUseCases();
  return useQuery({
    queryKey: DEVICES_KEY,
    queryFn: () => devices.list(),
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
      queryClient.invalidateQueries({ queryKey: PETS_LIST_KEY });
      queryClient.invalidateQueries({ queryKey: DEVICES_KEY });
    },
  });
}

export function useUnlinkDevice(petId: string) {
  const { devices } = useUseCases();
  const queryClient = useQueryClient();

  return useMutation({
    mutationFn: () => devices.unlink(petId),
    onSuccess: () => {
      queryClient.invalidateQueries({ queryKey: petKey(petId) });
      queryClient.invalidateQueries({ queryKey: PETS_LIST_KEY });
      queryClient.invalidateQueries({ queryKey: DEVICES_KEY });
    },
  });
}
