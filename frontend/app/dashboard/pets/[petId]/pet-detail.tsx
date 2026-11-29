"use client";

import Link from "next/link";
import { useRouter } from "next/navigation";
import { toWireDateInput } from "@/lib/domain/calendar-date";
import { errorMessage } from "@/lib/presentation/error-message";
import { useDeletePet, usePet, useUpdatePet } from "@/lib/presentation/hooks/use-pets";
import { formatBirthDate } from "@/lib/presentation/pet-labels";
import { toPetValues } from "@/lib/presentation/validation/pet";
import { PetForm } from "../pet-form";
import { FindMePanel } from "./find-me-panel";
import { PairingPanel } from "./pairing-panel";

export function PetDetail({ petId }: { petId: string }) {
  const router = useRouter();
  const pet = usePet(petId);
  const update = useUpdatePet(petId);
  const remove = useDeletePet();

  if (pet.isLoading) {
    return (
      <main className="mx-auto w-full max-w-2xl px-4 py-10">
        <p className="text-sm text-zinc-600 dark:text-zinc-400">Cargando mascota…</p>
      </main>
    );
  }

  if (pet.error || !pet.data) {
    return (
      <main className="mx-auto w-full max-w-2xl px-4 py-10">
        <p role="alert" className="text-sm text-red-600 dark:text-red-400">
          {errorMessage(pet.error)}
        </p>
        <Link
          href="/dashboard/pets"
          className="mt-4 inline-block text-sm font-medium underline underline-offset-4"
        >
          Volver a mis mascotas
        </Link>
      </main>
    );
  }

  const current = pet.data;

  return (
    <main className="mx-auto w-full max-w-2xl px-4 py-10">
      <Link
        href="/dashboard/pets"
        className="text-sm font-medium underline underline-offset-4"
      >
        ← Mis mascotas
      </Link>

      <div className="mt-4 flex flex-wrap items-start justify-between gap-3">
        <div>
          <h1 className="text-3xl font-semibold tracking-tight">{current.name}</h1>
          <p className="mt-2 text-sm text-zinc-600 dark:text-zinc-400">
            {current.deviceId ? "Collar vinculado" : "Sin collar vinculado"} · Nacimiento:{" "}
            {formatBirthDate(current.birthDate)}
          </p>
        </div>

        <button
          type="button"
          onClick={async () => {
            if (!window.confirm(`¿Eliminar a ${current.name}?`)) return;
            try {
              await remove.mutateAsync(petId);
              router.replace("/dashboard/pets");
            } catch {
              // The mutation error is rendered below.
            }
          }}
          disabled={remove.isPending}
          className="rounded-lg border border-red-200 px-3 py-1.5 text-sm font-medium text-red-700 transition-colors hover:bg-red-50 disabled:opacity-50 dark:border-red-900/50 dark:text-red-300 dark:hover:bg-red-950/40"
        >
          {remove.isPending ? "Eliminando…" : "Eliminar"}
        </button>
      </div>

      {remove.error ? (
        <p
          role="alert"
          className="mt-4 rounded-lg border border-red-200 bg-red-50 px-3 py-2 text-sm text-red-700 dark:border-red-900/50 dark:bg-red-950/40 dark:text-red-300"
        >
          {errorMessage(remove.error)}
        </p>
      ) : null}

      <PairingPanel
        key={`pairing-${current.id}`}
        petId={current.id}
        deviceId={current.deviceId}
      />

      <FindMePanel
        key={`find-me-${current.id}`}
        petId={current.id}
        deviceId={current.deviceId}
      />

      <div className="mt-6 rounded-2xl border border-black/[.08] bg-white p-6 dark:border-white/[.145] dark:bg-zinc-950">
        <PetForm
          key={`form-${current.id}`}
          initialValues={toPetValues(current)}
          submitLabel="Guardar cambios"
          error={update.error}
          onSubmit={async (values) => {
            try {
              await update.mutateAsync({
                name: values.name,
                species: values.species,
                breed: values.breed?.trim() || null,
                birthDate: toWireDateInput(values.birthDate) ?? null,
                photoUrl: values.photoUrl?.trim() || null,
              });
            } catch {
              // The mutation error is rendered by the form.
            }
          }}
        />

        {update.isSuccess ? (
          <p className="mt-3 text-sm text-green-700 dark:text-green-400">Cambios guardados.</p>
        ) : null}
      </div>
    </main>
  );
}
