import type { Device, ListDevicesParams, Paginated, PairingCode, Pet } from "@/lib/entities";
import type { DeviceRepository } from "@/lib/repositories/device.repository";

/** Pairing and linking operations. The port decides real vs fake behavior. */
export function createDeviceUseCases(port: DeviceRepository) {
  return {
    createCode: (label?: string): Promise<PairingCode> => port.createCode(label),
    list: (params?: ListDevicesParams): Promise<Paginated<Device>> => port.list(params),
    link: (petId: string, deviceId: string): Promise<Pet> => port.link(petId, deviceId),
    unlink: (petId: string): Promise<void> => port.unlink(petId),
  };
}
