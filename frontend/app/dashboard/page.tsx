"use client";

import { useRouter } from "next/navigation";
import { useEffect } from "react";
import { authErrorMessage } from "@/lib/auth-error";
import { ApiError } from "@/lib/entities";
import { useLogout, useMe } from "@/lib/hooks/use-auth";

export default function DashboardPage() {
  const router = useRouter();
  const me = useMe();
  const logout = useLogout();

  useEffect(() => {
    if (me.error instanceof ApiError && me.error.status === 401) {
      router.replace("/login");
    }
  }, [me.error, router]);

  if (me.isLoading) {
    return (
      <main className="flex flex-1 items-center justify-center px-4 py-10">
        <p className="text-sm text-zinc-600 dark:text-zinc-400">Cargando sesión…</p>
      </main>
    );
  }

  if (me.error || !me.data) {
    return (
      <main className="flex flex-1 items-center justify-center px-4 py-10">
        <p className="text-sm text-zinc-600 dark:text-zinc-400">
          {me.error instanceof ApiError && me.error.status === 401
            ? "Redirigiendo al inicio de sesión…"
            : authErrorMessage(me.error)}
        </p>
      </main>
    );
  }

  const user = me.data;

  return (
    <main className="flex flex-1 items-center justify-center px-4 py-10">
      <div className="w-full max-w-md rounded-2xl border border-black/[.08] bg-white p-8 shadow-sm dark:border-white/[.145] dark:bg-zinc-950">
        <h1 className="text-2xl font-semibold tracking-tight">Hola, {user.name}</h1>
        <p className="mt-2 text-sm text-zinc-600 dark:text-zinc-400">{user.email}</p>

        <button
          type="button"
          onClick={async () => {
            try {
              await logout.mutateAsync();
            } finally {
              router.replace("/login");
            }
          }}
          disabled={logout.isPending}
          className="mt-6 w-full rounded-lg border border-black/[.12] px-4 py-2.5 text-sm font-medium transition-colors hover:bg-black/[.04] disabled:opacity-50 dark:border-white/[.2] dark:hover:bg-white/[.06]"
        >
          {logout.isPending ? "Cerrando sesión…" : "Cerrar sesión"}
        </button>
      </div>
    </main>
  );
}
