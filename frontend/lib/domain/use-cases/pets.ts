import type {
  CreatePetInput,
  ListPetsParams,
  Paginated,
  Pet,
  UpdatePetInput,
} from "@/lib/domain/entities";
import type { PetRepository } from "@/lib/domain/ports/repositories";

/** Pet management operations. Cache handling stays in the hooks. */
export function createPetUseCases(port: PetRepository) {
  return {
    list: (params?: ListPetsParams): Promise<Paginated<Pet>> => port.list(params),
    get: (petId: string): Promise<Pet> => port.get(petId),
    create: (input: CreatePetInput): Promise<Pet> => port.create(input),
    update: (petId: string, input: UpdatePetInput): Promise<Pet> => port.update(petId, input),
    remove: (petId: string): Promise<void> => port.remove(petId),
  };
}
