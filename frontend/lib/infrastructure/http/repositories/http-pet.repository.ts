import { emptyResponseSchema, petDtoSchema, petListDtoSchema } from "@/lib/infrastructure/http/dto";
import type {
  CreatePetInput,
  ListPetsParams,
  Paginated,
  Pet,
  UpdatePetInput,
} from "@/lib/domain/entities";
import { apiFetch } from "@/lib/infrastructure/http/http-client";
import { toPet } from "@/lib/infrastructure/http/mappers";
import type { PetRepository } from "@/lib/domain/ports/repositories";

export class HttpPetRepository implements PetRepository {
  async list({ page = 1, limit = 20 }: ListPetsParams = {}): Promise<Paginated<Pet>> {
    const dto = await apiFetch(`/pets?page=${page}&limit=${limit}`, petListDtoSchema);
    const meta = dto.meta ?? { page, limit, total: dto.data.length };
    return { data: dto.data.map(toPet), meta };
  }

  async get(petId: string): Promise<Pet> {
    const dto = await apiFetch(`/pets/${encodeURIComponent(petId)}`, petDtoSchema);
    return toPet(dto);
  }

  async create(input: CreatePetInput): Promise<Pet> {
    const dto = await apiFetch("/pets", petDtoSchema, { method: "POST", body: input });
    return toPet(dto);
  }

  async update(petId: string, input: UpdatePetInput): Promise<Pet> {
    const dto = await apiFetch(`/pets/${encodeURIComponent(petId)}`, petDtoSchema, {
      method: "PATCH",
      body: input,
    });
    return toPet(dto);
  }

  async remove(petId: string): Promise<void> {
    await apiFetch(`/pets/${encodeURIComponent(petId)}`, emptyResponseSchema, {
      method: "DELETE",
    });
  }
}
