"use client";

import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import type { CommandStatus } from "@/lib/entities";
import { useUseCases } from "@/lib/use-cases-context";

const commandKey = (petId: string, commandId: string) =>
  ["pets", petId, "commands", commandId] as const;

export function useCapabilities() {
  const { capabilities } = useUseCases();
  return useQuery({
    queryKey: ["capabilities"],
    queryFn: () => capabilities.get(),
    retry: false,
  });
}

export function useFindMe(petId: string) {
  const { findMe } = useUseCases();
  const queryClient = useQueryClient();

  return useMutation({
    mutationFn: (durationS: number) => findMe.send(petId, durationS),
    onSuccess: (command) => {
      const pending: CommandStatus = {
        commandId: command.commandId,
        petId: command.petId,
        deviceId: command.deviceId,
        status: command.status,
        detail: null,
        updatedAt: command.createdAt,
      };
      queryClient.setQueryData(commandKey(petId, command.commandId), pending);
    },
  });
}

export function useCommandStatus(petId: string, commandId: string | undefined) {
  const { findMe } = useUseCases();
  return useQuery({
    queryKey: commandKey(petId, commandId ?? ""),
    queryFn: () => findMe.status(petId, commandId as string),
    enabled: Boolean(commandId),
    retry: false,
    refetchInterval: (query) => (query.state.data?.status === "pending" ? 2000 : false),
  });
}
