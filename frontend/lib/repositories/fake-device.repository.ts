import { ApiError, type Device, type Paginated, type PairingCode, type Pet } from "@/lib/entities";
import { fakeDevices, fakePets } from "./fake-store";
import type {
  DeviceRepository,
  ListDevicesParams,
} from "./device.repository";

let activeCode: PairingCode | null = null;
let discoverableDeviceId: string | null = null;

function requirePet(petId: string): Pet {
  const pet = fakePets.find((candidate) => candidate.id === petId);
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

function requireDevice(deviceId: string): Device {
  const device = fakeDevices.find((candidate) => candidate.deviceId === deviceId);
  if (!device) {
    throw new ApiError({
      status: 404,
      code: "DEVICE_NOT_FOUND",
      title: "Device not found",
      detail: "The requested device does not exist.",
    });
  }
  return device;
}

function codeIsValid(): boolean {
  return activeCode !== null && activeCode.expiresAt.getTime() > Date.now();
}

/** In-memory adapter for pairing and linking. No network, deterministic data. */
export class FakeDeviceRepository implements DeviceRepository {
  async createCode(): Promise<PairingCode> {
    const code = String(Math.floor(100_000 + Math.random() * 900_000));
    activeCode = { code, expiresAt: new Date(Date.now() + 600_000) };
    discoverableDeviceId = fakeDevices.find((device) => device.petId === null)?.deviceId ?? null;
    return activeCode;
  }

  async list({ page = 1, limit = 20 }: ListDevicesParams = {}): Promise<Paginated<Device>> {
    const visible = fakeDevices.filter(
      (device) => device.petId !== null || (codeIsValid() && device.deviceId === discoverableDeviceId),
    );
    const start = (page - 1) * limit;
    return {
      data: visible.slice(start, start + limit),
      meta: { page, limit, total: visible.length },
    };
  }

  async link(petId: string, deviceId: string): Promise<Pet> {
    const pet = requirePet(petId);
    const device = requireDevice(deviceId);

    if (device.petId && device.petId !== petId) {
      throw new ApiError({
        status: 409,
        code: "DEVICE_ALREADY_LINKED",
        title: "Device already linked",
        detail: "That collar is already linked to another pet.",
      });
    }
    if (pet.deviceId && pet.deviceId !== deviceId) {
      throw new ApiError({
        status: 409,
        code: "PET_ALREADY_HAS_DEVICE",
        title: "Pet already has a device",
        detail: "Unlink the current collar before linking a different one.",
      });
    }
    if (!device.petId && !codeIsValid()) {
      throw new ApiError({
        status: 409,
        code: "PAIRING_CODE_EXPIRED",
        title: "Pairing code expired",
        detail: "Generate a new pairing code and try again.",
      });
    }
    if (pet.deviceId === deviceId) {
      return pet;
    }

    pet.deviceId = deviceId;
    pet.updatedAt = new Date();
    device.petId = petId;
    device.online = true;
    device.lastSeenAt = new Date();
    return pet;
  }

  async unlink(petId: string): Promise<void> {
    const pet = requirePet(petId);
    if (!pet.deviceId) return;

    const device = fakeDevices.find((candidate) => candidate.deviceId === pet.deviceId);
    if (device?.petId === petId) {
      device.petId = null;
      device.online = false;
    }
    pet.deviceId = null;
    pet.updatedAt = new Date();
  }
}
