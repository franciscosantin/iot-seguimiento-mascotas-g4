"use client";

import {
  BatteryIndicator,
  DeviceMap,
  OnlineBadge,
  OvenbirdProvider,
  useDeviceStatus,
} from "@ovenbird/react";
import Link from "next/link";
import { useCallback, useState } from "react";
import { embedTokenRepository } from "@/lib/container";
import { errorMessage } from "@/lib/error-message";
import type { Pet } from "@/lib/entities";
import { usePets } from "@/lib/hooks/use-pets";
import { formatDate } from "@/lib/pet-labels";

const ovenbirdUrl = process.env.NEXT_PUBLIC_OVENBIRD_URL ?? "";

function DeviceStatus({ pet }: { pet: Pet }) {
  const status = useDeviceStatus(pet.deviceId as string);

  if (status.loading && !status.status) {
    return <p className="mt-3 text-sm text-zinc-600 dark:text-zinc-400">Consultando el collar…</p>;
  }

  if (status.error) {
    return (
      <p role="alert" className="mt-3 text-sm text-red-600 dark:text-red-400">
        {status.error.message}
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
        Último reporte: {formatDate(lastSeenAt)}
      </p>
    </div>
  );
}

function MapContent({
  pets,
  selectedId,
  onSelect,
}: {
  pets: Pet[];
  selectedId: string | null;
  onSelect: (petId: string) => void;
}) {
  const selected = pets.find((pet) => pet.id === selectedId) ?? pets[0];
  const petByDevice = new Map(pets.map((pet) => [pet.deviceId as string, pet.id]));

  return (
    <div className="mt-6 grid gap-6 lg:grid-cols-[minmax(0,1fr)_20rem]">
      <DeviceMap
        deviceIds={pets.map((pet) => pet.deviceId as string)}
        followDeviceId={selected.deviceId as string}
        height={420}
        onMarkerClick={(deviceId) => {
          const petId = petByDevice.get(deviceId);
          if (petId) onSelect(petId);
        }}
      />

      <aside className="rounded-2xl border border-black/[.08] bg-white p-4 dark:border-white/[.145] dark:bg-zinc-950">
        <h2 className="text-sm font-semibold">Mascotas en el mapa</h2>
        <ul className="mt-3 grid gap-2">
          {pets.map((pet) => (
            <li key={pet.id}>
              <button
                type="button"
                onClick={() => onSelect(pet.id)}
                className={`w-full rounded-lg px-3 py-2 text-left text-sm transition-colors ${
                  pet.id === selected.id
                    ? "bg-foreground text-background"
                    : "hover:bg-black/[.04] dark:hover:bg-white/[.06]"
                }`}
              >
                {pet.name}
              </button>
            </li>
          ))}
        </ul>
        <DeviceStatus pet={selected} />
      </aside>
    </div>
  );
}

export function MapPanel() {
  const pets = usePets();
  const [selectedId, setSelectedId] = useState<string | null>(null);
  const getToken = useCallback(async () => (await embedTokenRepository.get()).token, []);

  if (pets.isLoading) {
    return (
      <main className="mx-auto w-full max-w-4xl px-4 py-10">
        <p className="text-sm text-zinc-600 dark:text-zinc-400">Cargando mascotas…</p>
      </main>
    );
  }

  if (pets.error) {
    return (
      <main className="mx-auto w-full max-w-4xl px-4 py-10">
        <p role="alert" className="text-sm text-red-600 dark:text-red-400">
          {errorMessage(pets.error)}
        </p>
      </main>
    );
  }

  const linked = (pets.data?.data ?? []).filter((pet) => pet.deviceId);

  return (
    <main className="mx-auto w-full max-w-4xl px-4 py-10">
      <h1 className="text-3xl font-semibold tracking-tight">Mapa en vivo</h1>
      <p className="mt-2 text-sm text-zinc-600 dark:text-zinc-400">
        Ubicación y estado de las mascotas con collar vinculado.
      </p>

      {linked.length === 0 ? (
        <div className="mt-8 rounded-xl border border-dashed border-black/[.12] p-8 text-center dark:border-white/[.2]">
          <p className="text-sm text-zinc-600 dark:text-zinc-400">
            Ninguna mascota tiene un collar vinculado todavía.
          </p>
          <Link
            href="/dashboard/pets"
            className="mt-4 inline-block text-sm font-medium underline underline-offset-4"
          >
            Ver mis mascotas
          </Link>
        </div>
      ) : (
        <OvenbirdProvider baseUrl={ovenbirdUrl} getToken={getToken}>
          <MapContent pets={linked} selectedId={selectedId} onSelect={setSelectedId} />
        </OvenbirdProvider>
      )}
    </main>
  );
}
