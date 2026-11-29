import { AppError, type CommandStatus, type FindMeCommand } from "@/lib/domain/entities";
import type { FindMeRepository } from "@/lib/domain/ports/repositories";
import { fakePets } from "../fake-store";

let nextId = 1;
const commands = new Map<string, FindMeCommand>();
const acked = new Set<string>();

/** In-memory adapter for tests. The first status read is pending, then acked. */
export class FakeFindMeRepository implements FindMeRepository {
  async send(petId: string, durationS: number): Promise<FindMeCommand> {
    const pet = fakePets.find((candidate) => candidate.id === petId);
    if (!pet) throw new AppError("pet-not-found");
    if (!pet.deviceId) throw new AppError("pet-without-device");

    const now = new Date();
    const command: FindMeCommand = {
      commandId: `fake-command-${nextId++}`,
      petId,
      deviceId: pet.deviceId,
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
      throw new AppError("command-not-found");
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
