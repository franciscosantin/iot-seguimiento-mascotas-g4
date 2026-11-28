import type { Device, ListDevicesParams, Paginated, PairingCode, Pet } from "@/lib/entities";

/** Port for pairing and linking collars. Use cases never see fetch or the backend. */
export interface DeviceRepository {
  createCode(label?: string): Promise<PairingCode>;
  list(params?: ListDevicesParams): Promise<Paginated<Device>>;
  link(petId: string, deviceId: string): Promise<Pet>;
  unlink(petId: string): Promise<void>;
}
