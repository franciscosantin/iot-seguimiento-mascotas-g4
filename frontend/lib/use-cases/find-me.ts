import type { CommandStatus, FindMeCommand } from "@/lib/entities";
import type { FindMeRepository } from "@/lib/repositories/find-me.repository";

/** Find-and-guide variant operations, independent of polling and UI state. */
export function createFindMeUseCases(port: FindMeRepository) {
  return {
    send: (petId: string, durationS: number): Promise<FindMeCommand> => port.send(petId, durationS),
    status: (petId: string, commandId: string): Promise<CommandStatus> =>
      port.status(petId, commandId),
  };
}
