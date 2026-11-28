import type {
  CreatePetInput,
  ListPetsParams,
  Paginated,
  Pet,
  UpdatePetInput,
} from "@/lib/entities";

/** Port for pet management. Use cases depend on this, not on fetch or the backend. */
export interface PetRepository {
  list(params?: ListPetsParams): Promise<Paginated<Pet>>;
  get(petId: string): Promise<Pet>;
  create(input: CreatePetInput): Promise<Pet>;
  update(petId: string, input: UpdatePetInput): Promise<Pet>;
  remove(petId: string): Promise<void>;
}
