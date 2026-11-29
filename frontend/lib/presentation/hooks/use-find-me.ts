"use client";

import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import type { CommandStatus } from "@/lib/domain/entities";
import {
  findMeRetryDelay,
  isTransientFindMeError,
  shouldKeepPolling,
} from "@/lib/domain/find-me-status";
import { useUseCases } from "@/lib/presentation/use-cases-context";

const commandKey = (petId: string, commandId: string) =>
  ["pets", petId, "commands", commandId] as const;
const MAX_TRANSIENT_RETRIES = 3;
const POLL_INTERVAL_MS = 2000;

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
        expiresAt: command.expiresAt,
      };
      queryClient.setQueryData(commandKey(petId, command.commandId), pending);
    },
  });
}

export function useCommandStatus(petId: string, commandId: string | undefined) {
  const { findMe } = useUseCases();
  const queryClient = useQueryClient();
  const id = commandId ?? "";

  return useQuery({
    queryKey: commandKey(petId, id),
    queryFn: async () => {
      const status = await findMe.status(petId, id);
      const previous = queryClient.getQueryData<CommandStatus>(commandKey(petId, id));
      return { ...status, expiresAt: status.expiresAt ?? previous?.expiresAt };
    },
    enabled: Boolean(commandId),
    retry: (failureCount, error) =>
      failureCount < MAX_TRANSIENT_RETRIES && isTransientFindMeError(error),
    retryDelay: findMeRetryDelay,
    refetchInterval: (query) => (shouldKeepPolling(query.state.data) ? POLL_INTERVAL_MS : false),
  });
}
