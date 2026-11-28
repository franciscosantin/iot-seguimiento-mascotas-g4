"use client";

import { useEffect, useState, type Dispatch, type SetStateAction } from "react";
import { type Device, type PairingCode } from "@/lib/entities";
import { errorMessage } from "@/lib/error-message";
import {
  useInfiniteDevices,
  useLinkDevice,
  usePairingCode,
  useUnlinkDevice,
} from "@/lib/hooks/use-devices";
import { useInfiniteScroll } from "@/lib/hooks/use-infinite-scroll";
import { formatDate } from "@/lib/pet-labels";

const buttonClassName =
  "rounded-lg bg-foreground px-4 py-2.5 text-sm font-medium text-background transition-opacity hover:opacity-90 disabled:opacity-50";
const secondaryButtonClassName =
  "rounded-lg border border-black/[.12] px-3 py-1.5 text-sm font-medium transition-colors hover:bg-black/[.04] disabled:opacity-50 dark:border-white/[.2] dark:hover:bg-white/[.06]";
const alertClassName =
  "mt-3 rounded-lg border border-red-200 bg-red-50 px-3 py-2 text-sm text-red-700 dark:border-red-900/50 dark:bg-red-950/40 dark:text-red-300";

function useNow(active: boolean): [number, Dispatch<SetStateAction<number>>] {
  const [now, setNow] = useState(() => Date.now());

  useEffect(() => {
    if (!active) return;
    const timer = setInterval(() => setNow(Date.now()), 1000);
    return () => clearInterval(timer);
  }, [active]);

  return [now, setNow];
}

function Countdown({ code, now }: { code: PairingCode; now: number }) {
  const remaining = Math.max(0, Math.ceil((code.expiresAt.getTime() - now) / 1000));
  const minutes = Math.floor(remaining / 60);
  const seconds = String(remaining % 60).padStart(2, "0");

  return (
    <span className="text-sm text-zinc-600 dark:text-zinc-400">
      {remaining > 0 ? `Vence en ${minutes}:${seconds}` : "Vencido"}
    </span>
  );
}

function DeviceOption({
  device,
  pending,
  onLink,
}: {
  device: Device;
  pending: boolean;
  onLink: () => void;
}) {
  return (
    <li className="flex flex-wrap items-center justify-between gap-3 rounded-lg border border-black/[.08] p-3 dark:border-white/[.145]">
      <div>
        <p className="text-sm font-medium">{device.name}</p>
        <p className="mt-0.5 text-xs text-zinc-600 dark:text-zinc-400">
          {device.deviceId} · {device.online ? "En línea" : "Fuera de línea"} · Último visto:{" "}
          {formatDate(device.lastSeenAt)}
        </p>
      </div>
      <button type="button" onClick={onLink} disabled={pending} className={secondaryButtonClassName}>
        {pending ? "Vinculando…" : "Vincular"}
      </button>
    </li>
  );
}

export function PairingPanel({ petId, deviceId }: { petId: string; deviceId: string | null }) {
  const [code, setCode] = useState<PairingCode | null>(null);
  const visibleCode = deviceId ? null : code;
  const [now, setNow] = useNow(Boolean(visibleCode));
  const expired = visibleCode !== null && now >= visibleCode.expiresAt.getTime();
  const devices = useInfiniteDevices(Boolean(visibleCode) && !expired);
  const sentinelRef = useInfiniteScroll(
    devices.hasNextPage ?? false,
    devices.isFetchingNextPage,
    devices.fetchNextPage,
  );
  const codeMutation = usePairingCode();
  const unlink = useUnlinkDevice(petId);
  const link = useLinkDevice(petId, () => setCode(null));
  const allDevices = devices.data?.pages.flatMap((page) => page.data) ?? [];
  const freeDevices = allDevices.filter((device) => device.petId === null);

  return (
    <section className="mt-6 rounded-2xl border border-black/[.08] bg-white p-6 dark:border-white/[.145] dark:bg-zinc-950">
      <h2 className="text-lg font-semibold">Vincular collar</h2>

      {deviceId ? (
        <>
          <p className="mt-1 text-sm text-zinc-600 dark:text-zinc-400">
            Esta mascota tiene vinculado el dispositivo <span className="font-mono">{deviceId}</span>.
          </p>
          {unlink.error ? (
            <p role="alert" className={alertClassName}>
              {errorMessage(unlink.error)}
            </p>
          ) : null}
          <button
            type="button"
            onClick={async () => {
              if (!window.confirm("¿Desvincular el collar de esta mascota?")) return;
              try {
                await unlink.mutateAsync();
              } catch {
                // The mutation error is rendered above.
              }
            }}
            disabled={unlink.isPending}
            className={`mt-4 ${secondaryButtonClassName}`}
          >
            {unlink.isPending ? "Desvinculando…" : "Desvincular collar"}
          </button>
        </>
      ) : (
        <>
          <p className="mt-1 text-sm text-zinc-600 dark:text-zinc-400">
            Generá un código, ingresalo en la app móvil Ovenbird Smart y vinculá la unidad BLE del
            collar.
          </p>

          <button
            type="button"
            onClick={() =>
              codeMutation.mutate(undefined, {
                onSuccess: (newCode) => {
                  setCode(newCode);
                  setNow(Date.now());
                },
              })
            }
            disabled={codeMutation.isPending}
            className={`mt-4 ${buttonClassName}`}
          >
            {codeMutation.isPending ? "Generando código…" : "Generar código"}
          </button>

          {codeMutation.error ? (
            <p role="alert" className={alertClassName}>
              {errorMessage(codeMutation.error)}
            </p>
          ) : null}

          {visibleCode ? (
            <div className="mt-4 rounded-xl border border-black/[.08] p-4 dark:border-white/[.145]">
              <div className="flex flex-wrap items-baseline justify-between gap-2">
                <p className="text-sm font-medium">Código de emparejamiento</p>
                <Countdown code={visibleCode} now={now} />
              </div>
              <p className="mt-2 font-mono text-3xl font-semibold tracking-[0.3em]">
                {visibleCode.code}
              </p>
              <p className="mt-1 text-xs text-zinc-600 dark:text-zinc-400">
                Válido hasta {formatDate(visibleCode.expiresAt)}
              </p>

              <ol className="mt-4 list-decimal space-y-1 pl-5 text-sm text-zinc-600 dark:text-zinc-400">
                <li>Abrí Ovenbird Smart en tu celular.</li>
                <li>Encendé la unidad BLE y buscá el dispositivo del collar.</li>
                <li>Ingresá el código cuando la app lo pida.</li>
              </ol>

              {expired ? (
                <p role="alert" className={alertClassName}>
                  El código venció. Generá uno nuevo para seguir.
                </p>
              ) : (
                <>
                  <div className="mt-4 flex flex-wrap items-center gap-3">
                    <button
                      type="button"
                      onClick={() => devices.refetch()}
                      disabled={devices.isFetching}
                      className={secondaryButtonClassName}
                    >
                      {devices.isFetching ? "Buscando…" : "Buscar dispositivos"}
                    </button>
                    {devices.isFetching ? (
                      <span className="text-sm text-zinc-600 dark:text-zinc-400">
                        Buscando collares…
                      </span>
                    ) : null}
                  </div>

                  {devices.error ? (
                    <p role="alert" className={alertClassName}>
                      {errorMessage(devices.error)}
                    </p>
                  ) : null}

                  <ul className="mt-3 grid gap-2">
                    {freeDevices.map((device) => (
                      <DeviceOption
                        key={device.deviceId}
                        device={device}
                        pending={link.isPending && link.variables === device.deviceId}
                        onLink={() => {
                          link.mutate(device.deviceId);
                        }}
                      />
                    ))}
                  </ul>
                  <div ref={sentinelRef} aria-hidden="true" className="h-px" />
                  {devices.hasNextPage || devices.isFetchingNextPage ? (
                    <p
                      aria-live="polite"
                      className="mt-3 text-sm text-zinc-600 dark:text-zinc-400"
                    >
                      {devices.isFetchingNextPage
                        ? "Buscando más collares…"
                        : "Deslizá para ver más collares."}
                    </p>
                  ) : null}

                  {devices.data && !devices.hasNextPage && freeDevices.length === 0 ? (
                    <p className="mt-3 text-sm text-zinc-600 dark:text-zinc-400">
                      Todavía no apareció ningún collar nuevo. Repetí la búsqueda después de
                      ingresar el código en la app.
                    </p>
                  ) : null}

                  {link.error ? (
                    <p role="alert" className={alertClassName}>
                      {errorMessage(link.error)}
                    </p>
                  ) : null}
                </>
              )}
            </div>
          ) : null}
        </>
      )}
    </section>
  );
}
