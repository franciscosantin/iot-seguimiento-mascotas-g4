import { commandStatusDtoSchema, findMeCommandDtoSchema } from "@/lib/infrastructure/http/dto";
import type { CommandStatus, FindMeCommand } from "@/lib/domain/entities";
import { apiFetch } from "@/lib/infrastructure/http/http-client";
import { toCommandStatus, toFindMeCommand } from "@/lib/infrastructure/http/mappers";
import type { FindMeRepository } from "@/lib/domain/ports/repositories";

export class HttpFindMeRepository implements FindMeRepository {
  async send(petId: string, durationS: number): Promise<FindMeCommand> {
    const dto = await apiFetch(
      `/pets/${encodeURIComponent(petId)}/find-me`,
      findMeCommandDtoSchema,
      { method: "POST", body: { durationS } },
    );
    return toFindMeCommand(dto);
  }

  async status(petId: string, commandId: string): Promise<CommandStatus> {
    const dto = await apiFetch(
      `/pets/${encodeURIComponent(petId)}/commands/${encodeURIComponent(commandId)}`,
      commandStatusDtoSchema,
    );
    return toCommandStatus(dto);
  }
}
