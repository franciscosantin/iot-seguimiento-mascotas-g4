"use client";

import Link from "next/link";
import { useState } from "react";
import { errorMessage } from "@/lib/presentation/error-message";
import type { Pet } from "@/lib/domain/entities";
import { useEmbedToken } from "@/lib/presentation/hooks/use-embed-token";
import { useInfiniteScroll } from "@/lib/presentation/hooks/use-infinite-scroll";
import { useInfinitePets } from "@/lib/presentation/hooks/use-pets";
import { petMapAdapters } from "@/lib/presentation/map-adapter";

const { TelemetryProvider, PetMap, DeviceStatusCard } = petMapAdapters;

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

  return (
    <div className="mt-6 grid gap-6 lg:grid-cols-[minmax(0,1fr)_20rem]">
      <PetMap
        deviceIds={pets.map((pet) => pet.deviceId as string)}
        selectedDeviceId={selected.deviceId as string}
        onSelect={(deviceId) => {
          const petId = pets.find((pet) => pet.deviceId === deviceId)?.id;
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
        <DeviceStatusCard deviceId={selected.deviceId as string} />
      </aside>
    </div>
  );
}

export function MapPanel() {
  const pets = useInfinitePets();
  const sentinelRef = useInfiniteScroll(
    pets.hasNextPage ?? false,
    pets.isFetchingNextPage,
    pets.fetchNextPage,
  );
  const [selectedId, setSelectedId] = useState<string | null>(null);
  const { getToken, error: tokenError, attempt, retry: retryToken } = useEmbedToken();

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

  const linked =
    pets.data?.pages.flatMap((page) => page.data).filter((pet) => pet.deviceId) ?? [];
  // The SDK caches the embed token (scoped to these devices) in its provider.
  // Remount it when the linked set changes so the token and device list are fresh.
  const linkedKey = linked
    .map((pet) => pet.deviceId)
    .sort()
    .join(",");

  return (
    <main className="mx-auto w-full max-w-4xl px-4 py-10">
      <h1 className="text-3xl font-semibold tracking-tight">Mapa en vivo</h1>
      <p className="mt-2 text-sm text-zinc-600 dark:text-zinc-400">
        Ubicación y estado de las mascotas con collar vinculado.
      </p>
      <div ref={sentinelRef} aria-hidden="true" className="h-px" />

      {linked.length === 0 ? (
        pets.hasNextPage || pets.isFetchingNextPage ? (
          <p className="mt-8 text-sm text-zinc-600 dark:text-zinc-400">
            Buscando mascotas con collar…
          </p>
        ) : (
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
        )
      ) : (
        <>
          {tokenError ? (
            <div
              role="alert"
              className="mt-8 rounded-xl border border-red-200 bg-red-50 p-6 dark:border-red-900/50 dark:bg-red-950/40"
            >
              <p className="text-sm font-medium text-red-700 dark:text-red-300">
                No se pudo cargar el mapa.
              </p>
              <p className="mt-1 text-sm text-red-700 dark:text-red-300">
                {errorMessage(tokenError)}
              </p>
              <button
                type="button"
                onClick={retryToken}
                className="mt-4 rounded-lg border border-red-300 px-3 py-1.5 text-sm font-medium text-red-700 transition-colors hover:bg-red-100 dark:border-red-800 dark:text-red-300 dark:hover:bg-red-900/40"
              >
                Reintentar
              </button>
            </div>
          ) : (
            <TelemetryProvider key={`${attempt}:${linkedKey}`} getToken={getToken}>
              <MapContent pets={linked} selectedId={selectedId} onSelect={setSelectedId} />
            </TelemetryProvider>
          )}
          <p
            aria-live="polite"
            className="mt-3 text-center text-sm text-zinc-600 dark:text-zinc-400"
          >
            {pets.isFetchingNextPage
              ? "Cargando más mascotas…"
              : pets.hasNextPage
                ? "Deslizá para ver más mascotas."
                : null}
          </p>
        </>
      )}
    </main>
  );
}
