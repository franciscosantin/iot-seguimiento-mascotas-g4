"use client";

import Link from "next/link";
import { errorMessage } from "@/lib/presentation/error-message";
import { useInfinitePets } from "@/lib/presentation/hooks/use-pets";
import { useInfiniteScroll } from "@/lib/presentation/hooks/use-infinite-scroll";
import { formatBirthDate, speciesLabel } from "@/lib/presentation/pet-labels";

export default function PetsPage() {
  const pets = useInfinitePets();
  const sentinelRef = useInfiniteScroll(
    pets.hasNextPage ?? false,
    pets.isFetchingNextPage,
    pets.fetchNextPage,
  );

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

  const list = pets.data?.pages.flatMap((page) => page.data) ?? [];

  return (
    <main className="mx-auto w-full max-w-4xl px-4 py-10">
      <div className="flex flex-wrap items-start justify-between gap-3">
        <div>
          <h1 className="text-3xl font-semibold tracking-tight">Mis mascotas</h1>
          <p className="mt-2 text-sm text-zinc-600 dark:text-zinc-400">
            Seleccioná una mascota para editar sus datos.
          </p>
        </div>
        <Link
          href="/dashboard/pets/new"
          className="rounded-lg bg-foreground px-5 py-2.5 text-sm font-medium text-background transition-opacity hover:opacity-90"
        >
          Agregar mascota
        </Link>
      </div>

      {list.length === 0 ? (
        <div className="mt-8 rounded-xl border border-dashed border-black/[.12] p-8 text-center dark:border-white/[.2]">
          <p className="text-sm text-zinc-600 dark:text-zinc-400">
            Todavía no tenés mascotas registradas.
          </p>
          <Link
            href="/dashboard/pets/new"
            className="mt-4 inline-block text-sm font-medium underline underline-offset-4"
          >
            Crear la primera
          </Link>
        </div>
      ) : (
        <>
          <ul className="mt-6 grid gap-4 sm:grid-cols-2">
            {list.map((pet) => (
              <li key={pet.id}>
                <Link
                  href={`/dashboard/pets/${pet.id}`}
                  className="block h-full rounded-xl border border-black/[.08] bg-white p-5 transition-colors hover:bg-black/[.02] dark:border-white/[.145] dark:bg-zinc-950 dark:hover:bg-white/[.04]"
                >
                  <div className="flex items-start justify-between gap-3">
                    <h2 className="text-lg font-semibold">{pet.name}</h2>
                    <span className="rounded-full border border-black/[.12] px-2 py-0.5 text-xs text-zinc-600 dark:border-white/[.2] dark:text-zinc-400">
                      {speciesLabel(pet.species)}
                    </span>
                  </div>

                  <dl className="mt-4 space-y-1 text-sm text-zinc-600 dark:text-zinc-400">
                    <div className="flex justify-between gap-3">
                      <dt>Raza</dt>
                      <dd>{pet.breed || "—"}</dd>
                    </div>
                    <div className="flex justify-between gap-3">
                      <dt>Nacimiento</dt>
                      <dd>{formatBirthDate(pet.birthDate)}</dd>
                    </div>
                    <div className="flex justify-between gap-3">
                      <dt>Collar</dt>
                      <dd>{pet.deviceId ? "Vinculado" : "Sin vincular"}</dd>
                    </div>
                  </dl>
                </Link>
              </li>
            ))}
          </ul>
          <div ref={sentinelRef} aria-hidden="true" className="h-px" />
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
