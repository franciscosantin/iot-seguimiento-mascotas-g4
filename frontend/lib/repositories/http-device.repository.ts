import {
  deviceListDtoSchema,
  emptyResponseSchema,
  pairingCodeDtoSchema,
  petDtoSchema,
} from "@/lib/dto";
import type { Device, ListDevicesParams, Paginated, PairingCode, Pet } from "@/lib/entities";
import { apiFetch } from "@/lib/http-client";
import { toDevice, toPairingCode, toPet } from "@/lib/mappers";
import type { DeviceRepository } from "@/lib/ports/repositories";

export class HttpDeviceRepository implements DeviceRepository {
  async createCode(label?: string): Promise<PairingCode> {
    const dto = await apiFetch("/pairing-codes", pairingCodeDtoSchema, {
      method: "POST",
      body: { label },
    });
    return toPairingCode(dto);
  }

  async list({ page = 1, limit = 20 }: ListDevicesParams = {}): Promise<Paginated<Device>> {
    const query = new URLSearchParams({ page: String(page), limit: String(limit) });
    const dto = await apiFetch(`/devices?${query.toString()}`, deviceListDtoSchema);
    const meta = dto.meta ?? { page, limit, total: dto.data.length };
    return {
      data: dto.data.map(toDevice),
      meta: { page: meta.page, limit: meta.limit, total: meta.total },
    };
  }

  async link(petId: string, deviceId: string): Promise<Pet> {
    const dto = await apiFetch(
      `/pets/${encodeURIComponent(petId)}/device`,
      petDtoSchema,
      { method: "PUT", body: { deviceId } },
    );
    return toPet(dto);
  }

  async unlink(petId: string): Promise<void> {
    await apiFetch(`/pets/${encodeURIComponent(petId)}/device`, emptyResponseSchema, {
      method: "DELETE",
    });
  }
}
