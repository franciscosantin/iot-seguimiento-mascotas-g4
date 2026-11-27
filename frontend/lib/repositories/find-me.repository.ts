import type { CommandStatus, FindMeCommand } from "@/lib/entities";

/** Port for the find-and-guide variant. UI code depends on this, not on the backend. */
export interface FindMeRepository {
  send(petId: string, durationS: number): Promise<FindMeCommand>;
  status(petId: string, commandId: string): Promise<CommandStatus>;
}
