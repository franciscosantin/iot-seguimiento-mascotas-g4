import { ApiError, type CommandStatus, type FindMeCommand } from "@/lib/entities";
import type { FindMeRepository } from "./find-me.repository";

let nextId = 1;
const commands = new Map<string, FindMeCommand>();
const acked = new Set<string>();

/** In-memory adapter for tests. The first status read is pending, then acked. */
export class FakeFindMeRepository implements FindMeRepository {
  async send(petId: string, durationS: number): Promise<FindMeCommand> {
    const now = new Date();
    const command: FindMeCommand = {
      commandId: `fake-command-${nextId++}`,
      petId,
      deviceId: `fake-device-${petId}`,
      durationS,
      status: "pending",
      createdAt: now,
      expiresAt: new Date(now.getTime() + durationS * 1000),
    };
    commands.set(command.commandId, command);
    return command;
  }

  async status(petId: string, commandId: string): Promise<CommandStatus> {
    const command = commands.get(commandId);
    if (!command || command.petId !== petId) {
      throw new ApiError({
        status: 404,
        code: "COMMAND_NOT_FOUND",
        title: "Command not found",
        detail: "The requested command does not exist.",
      });
    }

    const status = acked.has(commandId) ? "acked" : "pending";
    acked.add(commandId);
    return {
      commandId,
      petId: command.petId,
      deviceId: command.deviceId,
      status,
      detail: null,
      updatedAt: new Date(),
    };
  }
}
