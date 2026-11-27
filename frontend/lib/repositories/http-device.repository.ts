import type { DeviceDto, PairingCodeDto, PaginatedDto, PetDto } from "@/lib/dto";
import type { Device, Paginated, PairingCode, Pet } from "@/lib/entities";
import { apiFetch } from "@/lib/http-client";
import { toDevice, toPairingCode, toPet } from "@/lib/mappers";
import type {
  DeviceRepository,
  ListDevicesParams,
} from "./device.repository";

interface DeviceListDto {
  data: DeviceDto[];
  meta?: PaginatedDto<DeviceDto>["meta"];
}

export class HttpDeviceRepository implements DeviceRepository {
  async createCode(label?: string): Promise<PairingCode> {
    const dto = await apiFetch<PairingCodeDto>("/pairing-codes", {
      method: "POST",
      body: { label },
    });
    return toPairingCode(dto);
  }

  async list({ page = 1, limit = 20 }: ListDevicesParams = {}): Promise<Paginated<Device>> {
    const query = new URLSearchParams({ page: String(page), limit: String(limit) });
    const dto = await apiFetch<DeviceListDto>(`/devices?${query.toString()}`);
    const meta = dto.meta ?? { page, limit, total: dto.data.length };
    return {
      data: dto.data.map(toDevice),
      meta: { page: meta.page, limit: meta.limit, total: meta.total },
    };
  }

  async link(petId: string, deviceId: string): Promise<Pet> {
    const dto = await apiFetch<PetDto>(`/pets/${encodeURIComponent(petId)}/device`, {
      method: "PUT",
      body: { deviceId },
    });
    return toPet(dto);
  }

  async unlink(petId: string): Promise<void> {
    await apiFetch<void>(`/pets/${encodeURIComponent(petId)}/device`, { method: "DELETE" });
  }
}
