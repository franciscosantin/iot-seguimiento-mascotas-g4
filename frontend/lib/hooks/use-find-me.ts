"use client";

import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import { capabilitiesRepository, findMeRepository } from "@/lib/container";
import type { CommandStatus } from "@/lib/entities";
import { createCapabilitiesUseCases } from "@/lib/use-cases/capabilities";
import { createFindMeUseCases } from "@/lib/use-cases/find-me";

const capabilitiesUseCases = createCapabilitiesUseCases(capabilitiesRepository);
const findMeUseCases = createFindMeUseCases(findMeRepository);

const commandKey = (petId: string, commandId: string) =>
  ["pets", petId, "commands", commandId] as const;

export function useCapabilities() {
  return useQuery({
    queryKey: ["capabilities"],
    queryFn: () => capabilitiesUseCases.get(),
    retry: false,
  });
}

export function useFindMe(petId: string) {
  const queryClient = useQueryClient();

  return useMutation({
    mutationFn: (durationS: number) => findMeUseCases.send(petId, durationS),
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
  return useQuery({
    queryKey: commandKey(petId, commandId ?? ""),
    queryFn: () => findMeUseCases.status(petId, commandId as string),
    enabled: Boolean(commandId),
    retry: false,
    refetchInterval: (query) => (query.state.data?.status === "pending" ? 2000 : false),
  });
}
