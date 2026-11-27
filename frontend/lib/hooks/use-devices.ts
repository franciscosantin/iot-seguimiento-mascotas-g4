"use client";

import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import { deviceRepository } from "@/lib/container";
import { PETS_LIST_KEY, petKey } from "./use-pets";

const DEVICES_KEY = ["devices"] as const;

export function usePairingCode() {
  return useMutation({
    mutationFn: (label?: string) => deviceRepository.createCode(label),
  });
}

export function useDevices(enabled: boolean) {
  return useQuery({
    queryKey: DEVICES_KEY,
    queryFn: () => deviceRepository.list(),
    enabled,
    retry: false,
  });
}

export function useLinkDevice(petId: string, onLinked?: () => void) {
  const queryClient = useQueryClient();

  return useMutation({
    mutationFn: (deviceId: string) => deviceRepository.link(petId, deviceId),
    onSuccess: (pet) => {
      onLinked?.();
      queryClient.setQueryData(petKey(petId), pet);
      queryClient.invalidateQueries({ queryKey: PETS_LIST_KEY });
      queryClient.invalidateQueries({ queryKey: DEVICES_KEY });
    },
  });
}

export function useUnlinkDevice(petId: string) {
  const queryClient = useQueryClient();

  return useMutation({
    mutationFn: () => deviceRepository.unlink(petId),
    onSuccess: () => {
      queryClient.invalidateQueries({ queryKey: petKey(petId) });
      queryClient.invalidateQueries({ queryKey: PETS_LIST_KEY });
      queryClient.invalidateQueries({ queryKey: DEVICES_KEY });
    },
  });
}
