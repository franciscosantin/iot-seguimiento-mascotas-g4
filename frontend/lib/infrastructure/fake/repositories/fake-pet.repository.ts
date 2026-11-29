import { parseCalendarDate } from "@/lib/domain/calendar-date";
import {
  AppError,
  type CreatePetInput,
  type ListPetsParams,
  type Paginated,
  type Pet,
  type UpdatePetInput,
} from "@/lib/domain/entities";
import { fakeDevices, fakePets, fakeState } from "../fake-store";
import type { PetRepository } from "@/lib/domain/ports/repositories";

function findOrThrow(petId: string): Pet {
  const pet = fakePets.find((candidate) => candidate.id === petId);
  if (!pet) {
    throw new AppError("pet-not-found");
  }
  return pet;
}

/** In-memory adapter for tests. No network, deterministic data. */
export class FakePetRepository implements PetRepository {
  async list({ page = 1, limit = 20 }: ListPetsParams = {}): Promise<Paginated<Pet>> {
    const start = (page - 1) * limit;
    return {
      data: fakePets.slice(start, start + limit),
      meta: { page, limit, total: fakePets.length },
    };
  }

  async get(petId: string): Promise<Pet> {
    return findOrThrow(petId);
  }

  async create(input: CreatePetInput): Promise<Pet> {
    const now = new Date();
    const pet: Pet = {
      id: `fake-pet-${fakeState.nextPetId++}`,
      name: input.name,
      species: input.species,
      breed: input.breed ?? null,
      birthDate: input.birthDate ? parseCalendarDate(input.birthDate) : null,
      photoUrl: input.photoUrl ?? null,
      deviceId: null,
      createdAt: now,
      updatedAt: now,
    };
    fakePets.push(pet);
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
            ? parseCalendarDate(input.birthDate)
            : null,
      photoUrl: input.photoUrl === undefined ? pet.photoUrl : input.photoUrl,
      updatedAt: new Date(),
    };
    const index = fakePets.findIndex((candidate) => candidate.id === petId);
    fakePets[index] = updated;
    return updated;
  }

  async remove(petId: string): Promise<void> {
    const pet = findOrThrow(petId);
    const device = fakeDevices.find((candidate) => candidate.deviceId === pet.deviceId);
    if (device?.petId === petId) {
      device.petId = null;
      device.online = false;
    }
    fakePets.splice(fakePets.indexOf(pet), 1);
  }
}
