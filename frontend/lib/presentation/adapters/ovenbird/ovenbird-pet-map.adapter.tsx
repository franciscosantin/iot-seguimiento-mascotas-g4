"use client";

import {
  BatteryIndicator,
  DeviceMap,
  OnlineBadge,
  OvenbirdProvider,
  useDeviceStatus,
} from "@ovenbird/react";
import { deviceStatusErrorMessage } from "@/lib/presentation/error-message";
import { LocalDateTime } from "@/lib/presentation/local-date-time";
import type {
  DeviceStatusCard as DeviceStatusCardPort,
  PetMap as PetMapPort,
  TelemetryProvider as TelemetryProviderPort,
} from "@/lib/presentation/ports/pet-map.port";

export const TelemetryProvider: TelemetryProviderPort = ({ children, getToken }) => (
  <OvenbirdProvider baseUrl={process.env.NEXT_PUBLIC_OVENBIRD_URL ?? ""} getToken={getToken}>
    {children}
  </OvenbirdProvider>
);

export const PetMap: PetMapPort = ({ deviceIds, selectedDeviceId, onSelect }) => (
  <DeviceMap
    deviceIds={deviceIds}
    followDeviceId={selectedDeviceId ?? undefined}
    height={420}
    onMarkerClick={onSelect}
  />
);

export const DeviceStatusCard: DeviceStatusCardPort = ({ deviceId }) => {
  const status = useDeviceStatus(deviceId);

  if (status.loading && !status.status) {
    return <p className="mt-3 text-sm text-zinc-600 dark:text-zinc-400">Consultando el collar…</p>;
  }

  if (status.error) {
    return (
      <p role="alert" className="mt-3 text-sm text-red-600 dark:text-red-400">
        {deviceStatusErrorMessage(status.error)}
      </p>
    );
  }

  const battery = status.status?.dps.battery_pct?.value;
  const lastSeenAt = status.status?.lastSeenAt
    ? new Date(status.status.lastSeenAt)
    : null;

  return (
    <div className="mt-3 grid gap-2">
      <OnlineBadge
        online={status.online}
        lastSeenAt={status.status?.lastSeenAt ?? null}
      />
      <BatteryIndicator pct={typeof battery === "number" ? battery : null} />
      <p className="text-sm text-zinc-600 dark:text-zinc-400">
        Último reporte: <LocalDateTime date={lastSeenAt} />
      </p>
    </div>
  );
};
