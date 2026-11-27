import Link from "next/link";

export default function Home() {
  return (
    <main className="flex flex-1 flex-col items-center justify-center gap-8 px-4 py-16 text-center">
      <div className="max-w-xl space-y-3">
        <h1 className="text-3xl font-semibold tracking-tight sm:text-4xl">
          Seguimiento de Mascotas
        </h1>
        <p className="text-zinc-600 dark:text-zinc-400">
          Consultá la ubicación y el estado de tu mascota desde la web.
        </p>
      </div>

      <div className="flex w-full max-w-xs flex-col gap-3 sm:w-auto sm:flex-row">
        <Link
          href="/login"
          className="rounded-lg bg-foreground px-5 py-2.5 text-sm font-medium text-background transition-opacity hover:opacity-90"
        >
          Iniciar sesión
        </Link>
        <Link
          href="/register"
          className="rounded-lg border border-black/[.12] px-5 py-2.5 text-sm font-medium transition-colors hover:bg-black/[.04] dark:border-white/[.2] dark:hover:bg-white/[.06]"
        >
          Crear cuenta
        </Link>
      </div>
    </main>
  );
}
