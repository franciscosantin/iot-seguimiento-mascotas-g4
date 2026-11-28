import type { PaginatedDto, PetDto } from "@/lib/dto";
import type {
  CreatePetInput,
  ListPetsParams,
  Paginated,
  Pet,
  UpdatePetInput,
} from "@/lib/entities";
import { apiFetch } from "@/lib/http-client";
import { toPet } from "@/lib/mappers";
import type { PetRepository } from "./pet.repository";

export class HttpPetRepository implements PetRepository {
  async list({ page = 1, limit = 20 }: ListPetsParams = {}): Promise<Paginated<Pet>> {
    const dto = await apiFetch<PaginatedDto<PetDto>>(`/pets?page=${page}&limit=${limit}`);
    const meta = dto.meta ?? { page, limit, total: dto.data.length };
    return { data: dto.data.map(toPet), meta };
  }

  async get(petId: string): Promise<Pet> {
    const dto = await apiFetch<PetDto>(`/pets/${encodeURIComponent(petId)}`);
    return toPet(dto);
  }

  async create(input: CreatePetInput): Promise<Pet> {
    const dto = await apiFetch<PetDto>("/pets", { method: "POST", body: input });
    return toPet(dto);
  }

  async update(petId: string, input: UpdatePetInput): Promise<Pet> {
    const dto = await apiFetch<PetDto>(`/pets/${encodeURIComponent(petId)}`, {
      method: "PATCH",
      body: input,
    });
    return toPet(dto);
  }

  async remove(petId: string): Promise<void> {
    await apiFetch<void>(`/pets/${encodeURIComponent(petId)}`, { method: "DELETE" });
  }
}
