import type { CommandStatus, FindMeCommand } from "@/lib/domain/entities";
import type { FindMeRepository } from "@/lib/domain/ports/repositories";

/** Find-and-guide variant operations, independent of polling and UI state. */
export function createFindMeUseCases(port: FindMeRepository) {
  return {
    send: (petId: string, durationS: number): Promise<FindMeCommand> => port.send(petId, durationS),
    status: (petId: string, commandId: string): Promise<CommandStatus> =>
      port.status(petId, commandId),
  };
}
