"use client";

import { useRouter } from "next/navigation";
import { toWireDateInput } from "@/lib/domain/calendar-date";
import { useCreatePet } from "@/lib/presentation/hooks/use-pets";
import type { PetValues } from "@/lib/presentation/validation/pet";
import { PetForm } from "../pet-form";

const initialValues: PetValues = {
  name: "",
  species: "dog",
  breed: "",
  birthDate: "",
  photoUrl: "",
};

export default function NewPetPage() {
  const router = useRouter();
  const create = useCreatePet();

  return (
    <main className="mx-auto w-full max-w-2xl px-4 py-10">
      <h1 className="text-3xl font-semibold tracking-tight">Agregar mascota</h1>
      <p className="mt-2 text-sm text-zinc-600 dark:text-zinc-400">
        Completá los datos básicos. Después vas a poder vincular un collar.
      </p>

      <div className="mt-6 rounded-2xl border border-black/[.08] bg-white p-6 dark:border-white/[.145] dark:bg-zinc-950">
        <PetForm
          initialValues={initialValues}
          submitLabel="Crear mascota"
          error={create.error}
          onSubmit={async (values) => {
            try {
              const pet = await create.mutateAsync({
                name: values.name,
                species: values.species,
                breed: values.breed?.trim() || undefined,
                birthDate: toWireDateInput(values.birthDate),
                photoUrl: values.photoUrl?.trim() || undefined,
              });
              router.replace(`/dashboard/pets/${pet.id}`);
            } catch {
              // The mutation error is rendered by the form.
            }
          }}
        />
      </div>
    </main>
  );
}
