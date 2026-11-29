import type { Device, Pet } from "@/lib/domain/entities";

const createdAt = new Date("2026-01-01T00:00:00.000Z");
const lunaSeenAt = new Date("2026-11-27T12:00:00.000Z");
const spareSeenAt = new Date("2026-11-27T11:00:00.000Z");

/** Shared in-memory state so linking a collar updates pets, devices and the fake map. */
export const fakeState = {
  nextPetId: 3,
};

export const fakePets: Pet[] = [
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

export const fakeDevices: Device[] = [
  {
    deviceId: "fake-device-1",
    name: "Collar de Luna",
    productId: "ob.lora.unit",
    online: true,
    lastSeenAt: lunaSeenAt,
    petId: "fake-pet-1",
  },
  {
    deviceId: "fake-device-2",
    name: "Collar disponible",
    productId: "ob.lora.unit",
    online: false,
    lastSeenAt: spareSeenAt,
    petId: null,
  },
];
