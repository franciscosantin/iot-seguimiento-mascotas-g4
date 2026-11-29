"use client";

import Link from "next/link";
import { useMe } from "@/lib/presentation/hooks/use-auth";

export default function DashboardPage() {
  const me = useMe();

  return (
    <main className="mx-auto w-full max-w-4xl px-4 py-10">
      <h1 className="text-3xl font-semibold tracking-tight">
        Hola{me.data ? `, ${me.data.name}` : ""}
      </h1>
      <p className="mt-2 text-zinc-600 dark:text-zinc-400">
        Administrá tus mascotas y revisá su estado.
      </p>

      <Link
        href="/dashboard/pets"
        className="mt-6 inline-block rounded-lg bg-foreground px-5 py-2.5 text-sm font-medium text-background transition-opacity hover:opacity-90"
      >
        Ver mis mascotas
      </Link>
    </main>
  );
}
