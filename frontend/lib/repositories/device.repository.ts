import type { Device, Paginated, PairingCode, Pet } from "@/lib/entities";

export interface ListDevicesParams {
  page?: number;
  limit?: number;
}

/** Port for pairing and linking collars. UI code never sees fetch or the backend. */
export interface DeviceRepository {
  createCode(label?: string): Promise<PairingCode>;
  list(params?: ListDevicesParams): Promise<Paginated<Device>>;
  link(petId: string, deviceId: string): Promise<Pet>;
  unlink(petId: string): Promise<void>;
}
