import {
  DeviceStatusCard as FakeDeviceStatusCard,
  PetMap as FakePetMap,
  TelemetryProvider as FakeTelemetryProvider,
} from "@/lib/presentation/adapters/ovenbird/fake-pet-map.adapter";
import {
  DeviceStatusCard as OvenbirdDeviceStatusCard,
  PetMap as OvenbirdPetMap,
  TelemetryProvider as OvenbirdTelemetryProvider,
} from "@/lib/presentation/adapters/ovenbird/ovenbird-pet-map.adapter";
import type { PetMapAdapters } from "@/lib/presentation/ports/pet-map.port";

/** Same build-time switch as the repository container, but for the Ovenbird view layer. */
const useFakes = process.env.NEXT_PUBLIC_DATA_MODE === "fake";

export const petMapAdapters: PetMapAdapters = useFakes
  ? {
      TelemetryProvider: FakeTelemetryProvider,
      PetMap: FakePetMap,
      DeviceStatusCard: FakeDeviceStatusCard,
    }
  : {
      TelemetryProvider: OvenbirdTelemetryProvider,
      PetMap: OvenbirdPetMap,
      DeviceStatusCard: OvenbirdDeviceStatusCard,
    };
