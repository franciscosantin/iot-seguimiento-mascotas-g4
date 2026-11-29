"use client";

import Link from "next/link";
import { useRouter } from "next/navigation";
import { useEffect, type ReactNode } from "react";
import { AppError } from "@/lib/domain/entities";
import { errorMessage } from "@/lib/presentation/error-message";
import { useLogout, useMe } from "@/lib/presentation/hooks/use-auth";

export default function DashboardLayout({ children }: { children: ReactNode }) {
  const router = useRouter();
  const me = useMe();
  const logout = useLogout();
  const sessionReady = Boolean(me.data);
  const sessionError = sessionReady ? null : me.error;

  useEffect(() => {
    if (me.error instanceof AppError && me.error.kind === "unauthorized") {
      router.replace("/login");
    }
  }, [me.error, router]);

  return (
    <>
      {sessionReady ? null : (
        <main className="flex flex-1 items-center justify-center px-4 py-10">
          {sessionError instanceof AppError && sessionError.kind === "unauthorized" ? (
            <p className="text-sm text-zinc-600 dark:text-zinc-400">
              Redirigiendo al inicio de sesión…
            </p>
          ) : sessionError ? (
            <div className="grid justify-items-center gap-3 text-center">
              <p role="alert" className="text-sm text-red-600 dark:text-red-400">
                {errorMessage(sessionError)}
              </p>
              <button
                type="button"
                onClick={() => me.refetch()}
                disabled={me.isFetching}
                className="rounded-lg border border-black/[.12] px-3 py-1.5 text-sm font-medium transition-colors hover:bg-black/[.04] disabled:opacity-50 dark:border-white/[.2] dark:hover:bg-white/[.06]"
              >
                Reintentar
              </button>
            </div>
          ) : (
            <p className="text-sm text-zinc-600 dark:text-zinc-400">Cargando sesión…</p>
          )}
        </main>
      )}

      <div className={sessionReady ? "flex flex-1 flex-col" : "hidden"}>
        <header className="border-b border-black/[.08] dark:border-white/[.145]">
          <div className="mx-auto flex w-full max-w-4xl items-center justify-between gap-4 px-4 py-3">
            <Link href="/dashboard" className="text-sm font-semibold">
              Seguimiento
            </Link>

            <nav className="flex flex-wrap items-center gap-4 text-sm">
              <Link
                href="/dashboard/mapa"
                className="text-zinc-600 hover:text-foreground dark:text-zinc-400 dark:hover:text-foreground"
              >
                Mapa
              </Link>
              <Link
                href="/dashboard/pets"
                className="text-zinc-600 hover:text-foreground dark:text-zinc-400 dark:hover:text-foreground"
              >
                Mis mascotas
              </Link>
              <span className="hidden text-zinc-500 sm:inline">{me.data?.name}</span>
              {logout.error ? (
                <span role="alert" className="text-sm text-red-600 dark:text-red-400">
                  {errorMessage(logout.error)}
                </span>
              ) : null}
              <button
                type="button"
                onClick={async () => {
                  try {
                    await logout.mutateAsync();
                    router.replace("/login");
                  } catch {
                    // The mutation error is rendered next to the button.
                  }
                }}
                disabled={logout.isPending}
                className="rounded-lg border border-black/[.12] px-3 py-1.5 text-sm font-medium transition-colors hover:bg-black/[.04] disabled:opacity-50 dark:border-white/[.2] dark:hover:bg-white/[.06]"
              >
                {logout.isPending ? "Saliendo…" : "Salir"}
              </button>
            </nav>
          </div>
        </header>

        <div className="flex flex-1 flex-col">{children}</div>
      </div>
    </>
  );
}
