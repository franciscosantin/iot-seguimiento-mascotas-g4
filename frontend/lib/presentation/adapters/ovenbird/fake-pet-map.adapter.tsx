"use client";

import type { DeviceStatus } from "@/lib/domain/entities";
import { LocalDateTime } from "@/lib/presentation/local-date-time";
import type {
  DeviceStatusCard as DeviceStatusCardPort,
  PetMap as PetMapPort,
  TelemetryProvider as TelemetryProviderPort,
} from "@/lib/presentation/ports/pet-map.port";

const statuses: Record<string, DeviceStatus> = {
  "fake-device-1": {
    deviceId: "fake-device-1",
    online: true,
    batteryPct: 87,
    lastSeenAt: new Date("2026-11-27T12:00:00.000Z"),
    location: { lat: -38.0055, lon: -57.5426 },
  },
  "fake-device-2": {
    deviceId: "fake-device-2",
    online: false,
    batteryPct: 42,
    lastSeenAt: new Date("2026-11-27T11:00:00.000Z"),
    location: null,
  },
};

function statusFor(deviceId: string): DeviceStatus {
  return (
    statuses[deviceId] ?? {
      deviceId,
      online: false,
      batteryPct: null,
      lastSeenAt: null,
      location: null,
    }
  );
}

export const TelemetryProvider: TelemetryProviderPort = ({ children }) => <>{children}</>;

export const PetMap: PetMapPort = ({ deviceIds, selectedDeviceId, onSelect }) => (
  <div className="mt-6 rounded-2xl border border-dashed border-black/[.12] p-5 dark:border-white/[.2]">
    <p className="text-sm text-zinc-600 dark:text-zinc-400">
      Vista simulada: dispositivos con collar vinculado.
    </p>
    <ul className="mt-3 grid gap-2">
      {deviceIds.map((deviceId) => {
        const status = statusFor(deviceId);
        return (
          <li key={deviceId}>
            <button
              type="button"
              onClick={() => onSelect(deviceId)}
              className={`w-full rounded-lg px-3 py-2 text-left text-sm transition-colors ${
                deviceId === selectedDeviceId
                  ? "bg-foreground text-background"
                  : "hover:bg-black/[.04] dark:hover:bg-white/[.06]"
              }`}
            >
              <span className="font-medium">{deviceId}</span>
              <span className="ml-3 text-zinc-600 dark:text-zinc-400">
                {status.online ? "En línea" : "Fuera de línea"}
                {status.location
                  ? ` · ${status.location.lat}, ${status.location.lon}`
                  : " · Sin ubicación"}
              </span>
            </button>
          </li>
        );
      })}
    </ul>
  </div>
);

export const DeviceStatusCard: DeviceStatusCardPort = ({ deviceId }) => {
  const status = statusFor(deviceId);

  return (
    <div className="mt-3 grid gap-2">
      <span
        className={`inline-flex w-fit items-center gap-2 rounded-full px-3 py-1 text-xs font-semibold ${
          status.online
            ? "bg-green-100 text-green-800 dark:bg-green-950/50 dark:text-green-300"
            : "bg-red-100 text-red-800 dark:bg-red-950/50 dark:text-red-300"
        }`}
      >
        {status.online ? "En línea" : "Fuera de línea"}
      </span>
      <span className="text-sm text-zinc-600 dark:text-zinc-400">
        Batería: {status.batteryPct === null ? "Sin datos" : `${status.batteryPct}%`}
      </span>
      <p className="text-sm text-zinc-600 dark:text-zinc-400">
        Último reporte: <LocalDateTime date={status.lastSeenAt} />
      </p>
    </div>
  );
};
