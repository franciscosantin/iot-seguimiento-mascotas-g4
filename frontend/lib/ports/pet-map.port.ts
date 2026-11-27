import type { ComponentType, ReactNode } from "react";

/** App-owned contracts for the map. Presentation imports these, never the Ovenbird SDK. */
export interface TelemetryProviderProps {
  children: ReactNode;
  getToken: () => Promise<string>;
}

export interface PetMapProps {
  deviceIds: string[];
  selectedDeviceId: string | null;
  onSelect: (deviceId: string) => void;
}

export interface DeviceStatusCardProps {
  deviceId: string;
}

export type TelemetryProvider = ComponentType<TelemetryProviderProps>;
export type PetMap = ComponentType<PetMapProps>;
export type DeviceStatusCard = ComponentType<DeviceStatusCardProps>;

export interface PetMapAdapters {
  TelemetryProvider: TelemetryProvider;
  PetMap: PetMap;
  DeviceStatusCard: DeviceStatusCard;
}
