"use client";

import { Field, Form, Formik } from "formik";
import { useEffect, useState } from "react";
import type { CommandStatus, FindMeCommand } from "@/lib/domain/entities";
import { commandDetailMessage, errorMessage } from "@/lib/presentation/error-message";
import { supportsFindMe } from "@/lib/domain/find-me-capability";
import { useCapabilities, useCommandStatus, useFindMe } from "@/lib/presentation/hooks/use-find-me";
import {
  findMeSchema,
  initialFindMeValues,
  type FindMeValues,
} from "@/lib/presentation/validation/find-me";
import { toFormikErrors } from "@/lib/presentation/validation/formik";

const inputClassName =
  "mt-1 w-full rounded-lg border border-black/[.12] bg-white px-3 py-2 text-sm outline-none focus:border-black dark:border-white/[.2] dark:bg-black dark:focus:border-white";
const alertClassName =
  "mt-3 rounded-lg border border-red-200 bg-red-50 px-3 py-2 text-sm text-red-700 dark:border-red-900/50 dark:bg-red-950/40 dark:text-red-300";
const durations = [0, 5, 10, 15, 30, 60];

function statusMessage(
  status: CommandStatus["status"] | undefined,
  detail: string | null | undefined,
  expired: boolean,
): string {
  if (status === "pending" && expired) {
    return "El comando expiró antes de ser confirmado.";
  }

  let message: string;
  switch (status) {
    case "pending":
      message = "Comando enviado. Esperando confirmación del collar…";
      break;
    case "acked":
      message = "El collar confirmó el comando.";
      break;
    case "failed":
      message = "El collar no confirmó el comando. Volvé a intentarlo.";
      break;
    case "expired":
      message = "El comando expiró antes de ser confirmado.";
      break;
    default:
      return "";
  }

  const mappedDetail = commandDetailMessage(detail);
  return mappedDetail ? `${message} ${mappedDetail}` : message;
}

export function FindMePanel({ petId, deviceId }: { petId: string; deviceId: string | null }) {
  const capabilities = useCapabilities();
  const findMe = useFindMe(petId);
  const [command, setCommand] = useState<FindMeCommand | null>(null);
  const [expired, setExpired] = useState(false);
  const status = useCommandStatus(petId, command?.commandId);
  const expiresAtMs = (status.data?.expiresAt ?? command?.expiresAt)?.getTime() ?? null;

  useEffect(() => {
    if (expiresAtMs === null) return;
    const timeout = setTimeout(
      () => setExpired(true),
      Math.max(0, expiresAtMs - Date.now()),
    );
    return () => clearTimeout(timeout);
  }, [expiresAtMs]);

  if (capabilities.isLoading) {
    return (
      <p className="mt-6 text-sm text-zinc-600 dark:text-zinc-400">
        Cargando funciones disponibles…
      </p>
    );
  }

  if (capabilities.error || !capabilities.data) {
    return (
      <section className="mt-6 rounded-2xl border border-black/[.08] bg-white p-6 dark:border-white/[.145] dark:bg-zinc-950">
        <h2 className="text-lg font-semibold">Buscar mascota</h2>
        <p role="alert" className={alertClassName}>
          {errorMessage(capabilities.error)}
        </p>
        <button
          type="button"
          onClick={() => capabilities.refetch()}
          className="mt-3 rounded-lg border border-black/[.12] px-3 py-1.5 text-sm font-medium transition-colors hover:bg-black/[.04] dark:border-white/[.2] dark:hover:bg-white/[.06]"
        >
          Reintentar
        </button>
      </section>
    );
  }

  if (!supportsFindMe(capabilities.data)) {
    return null;
  }

  return (
    <section className="mt-6 rounded-2xl border border-black/[.08] bg-white p-6 dark:border-white/[.145] dark:bg-zinc-950">
      <h2 className="text-lg font-semibold">Buscar mascota</h2>

      {deviceId ? (
        <>
          <p className="mt-1 text-sm text-zinc-600 dark:text-zinc-400">
            Activá la sirena del collar para ayudar a encontrarla.
          </p>

          <Formik<FindMeValues>
            initialValues={initialFindMeValues}
            validate={(values) => {
              const result = findMeSchema.safeParse(values);
              return result.success ? {} : toFormikErrors<FindMeValues>(result.error);
            }}
            onSubmit={async (values) => {
              try {
                const created = await findMe.mutateAsync(Number(values.durationS));
                setExpired(false);
                setCommand(created);
              } catch {
                // The mutation error is rendered below.
              }
            }}
          >
            {({ errors, touched, isSubmitting }) => (
              <Form className="mt-4" noValidate>
                <label htmlFor="durationS" className="text-sm font-medium">
                  Duración
                </label>
                <Field as="select" id="durationS" name="durationS" className={inputClassName}>
                  {durations.map((seconds) => (
                    <option key={seconds} value={seconds}>
                      {seconds === 0 ? "Detener" : `${seconds} s`}
                    </option>
                  ))}
                </Field>
                {errors.durationS && touched.durationS ? (
                  <p className="mt-1 text-sm text-red-600 dark:text-red-400">
                    {errors.durationS}
                  </p>
                ) : null}

                <button
                  type="submit"
                  disabled={isSubmitting}
                  className="mt-4 w-full rounded-lg bg-foreground px-4 py-2.5 text-sm font-medium text-background transition-opacity hover:opacity-90 disabled:opacity-50"
                >
                  {isSubmitting ? "Enviando…" : "Enviar comando"}
                </button>
              </Form>
            )}
          </Formik>

          {findMe.error ? (
            <p role="alert" className={alertClassName}>
              {errorMessage(findMe.error)}
            </p>
          ) : null}

          {status.error ? (
            <p role="alert" className={alertClassName}>
              {errorMessage(status.error)}
            </p>
          ) : null}

          {command ? (
            <p className="mt-3 text-sm text-zinc-600 dark:text-zinc-400">
              {statusMessage(status.data?.status ?? command.status, status.data?.detail, expired)}
            </p>
          ) : null}
        </>
      ) : (
        <p className="mt-1 text-sm text-zinc-600 dark:text-zinc-400">
          Esta mascota no tiene un collar vinculado, así que no se puede usar esta función.
        </p>
      )}
    </section>
  );
}
