import { ApiError, type Paginated, type Pet } from "@/lib/entities";
import type {
  CreatePetInput,
  ListPetsParams,
  PetRepository,
  UpdatePetInput,
} from "./pet.repository";

let nextId = 3;
const createdAt = new Date("2026-01-01T00:00:00.000Z");
const pets: Pet[] = [
  {
    id: "fake-pet-1",
    name: "Luna",
    species: "dog",
    breed: "Mestiza",
    birthDate: new Date("2022-03-10T00:00:00.000Z"),
    photoUrl: null,
    deviceId: "fake-device-1",
    createdAt,
    updatedAt: createdAt,
  },
  {
    id: "fake-pet-2",
    name: "Simón",
    species: "cat",
    breed: null,
    birthDate: null,
    photoUrl: null,
    deviceId: null,
    createdAt,
    updatedAt: createdAt,
  },
];

function findOrThrow(petId: string): Pet {
  const pet = pets.find((candidate) => candidate.id === petId);
  if (!pet) {
    throw new ApiError({
      status: 404,
      code: "PET_NOT_FOUND",
      title: "Pet not found",
      detail: "The requested pet does not exist.",
    });
  }
  return pet;
}

/** In-memory adapter for tests. No network, deterministic data. */
export class FakePetRepository implements PetRepository {
  async list({ page = 1, limit = 20 }: ListPetsParams = {}): Promise<Paginated<Pet>> {
    const start = (page - 1) * limit;
    return {
      data: pets.slice(start, start + limit),
      meta: { page, limit, total: pets.length },
    };
  }

  async get(petId: string): Promise<Pet> {
    return findOrThrow(petId);
  }

  async create(input: CreatePetInput): Promise<Pet> {
    const now = new Date();
    const pet: Pet = {
      id: `fake-pet-${nextId++}`,
      name: input.name,
      species: input.species,
      breed: input.breed ?? null,
      birthDate: input.birthDate ? new Date(input.birthDate) : null,
      photoUrl: input.photoUrl ?? null,
      deviceId: null,
      createdAt: now,
      updatedAt: now,
    };
    pets.push(pet);
    return pet;
  }

  async update(petId: string, input: UpdatePetInput): Promise<Pet> {
    const pet = findOrThrow(petId);
    const updated: Pet = {
      ...pet,
      name: input.name ?? pet.name,
      species: input.species ?? pet.species,
      breed: input.breed === undefined ? pet.breed : input.breed,
      birthDate:
        input.birthDate === undefined
          ? pet.birthDate
          : input.birthDate
            ? new Date(input.birthDate)
            : null,
      photoUrl: input.photoUrl === undefined ? pet.photoUrl : input.photoUrl,
      updatedAt: new Date(),
    };
    const index = pets.findIndex((candidate) => candidate.id === petId);
    pets[index] = updated;
    return updated;
  }

  async remove(petId: string): Promise<void> {
    const index = pets.findIndex((candidate) => candidate.id === petId);
    if (index === -1) {
      findOrThrow(petId);
    }
    pets.splice(index, 1);
  }
}
