import type { Paginated, Pet, Species } from "@/lib/entities";

export interface ListPetsParams {
  page?: number;
  limit?: number;
}

export interface CreatePetInput {
  name: string;
  species: Species;
  breed?: string;
  birthDate?: string;
  photoUrl?: string;
}

export interface UpdatePetInput {
  name?: string;
  species?: Species;
  breed?: string | null;
  birthDate?: string | null;
  photoUrl?: string | null;
}

/** Port for pet management. UI code depends on this, not on fetch or the backend. */
export interface PetRepository {
  list(params?: ListPetsParams): Promise<Paginated<Pet>>;
  get(petId: string): Promise<Pet>;
  create(input: CreatePetInput): Promise<Pet>;
  update(petId: string, input: UpdatePetInput): Promise<Pet>;
  remove(petId: string): Promise<void>;
}
