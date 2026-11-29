"use client";

import { Field, Form, Formik } from "formik";
import Link from "next/link";
import { useRouter } from "next/navigation";
import { errorMessage } from "@/lib/presentation/error-message";
import { useLogin } from "@/lib/presentation/hooks/use-auth";
import {
  loginSchema,
  toFormikErrors,
  type LoginValues,
} from "@/lib/presentation/validation/auth";

const initialValues: LoginValues = { email: "", password: "" };

export default function LoginPage() {
  const router = useRouter();
  const login = useLogin();

  return (
    <main className="flex flex-1 items-center justify-center px-4 py-10">
      <div className="w-full max-w-md rounded-2xl border border-black/[.08] bg-white p-8 shadow-sm dark:border-white/[.145] dark:bg-zinc-950">
        <h1 className="text-2xl font-semibold tracking-tight">Iniciar sesión</h1>
        <p className="mt-2 text-sm text-zinc-600 dark:text-zinc-400">
          Accedé al panel de seguimiento de tus mascotas.
        </p>

        <Formik
          initialValues={initialValues}
          validate={(values) => {
            const result = loginSchema.safeParse(values);
            return result.success ? {} : toFormikErrors<LoginValues>(result.error);
          }}
          onSubmit={async (values, helpers) => {
            try {
              await login.mutateAsync(values);
              router.replace("/dashboard");
            } catch {
              // The mutation error is rendered below.
            } finally {
              helpers.setSubmitting(false);
            }
          }}
        >
          {({ errors, touched, isSubmitting }) => (
            <Form className="mt-6 space-y-4" noValidate>
              <div>
                <label htmlFor="email" className="text-sm font-medium">
                  Correo electrónico
                </label>
                <Field
                  id="email"
                  name="email"
                  type="email"
                  autoComplete="email"
                  className="mt-1 w-full rounded-lg border border-black/[.12] bg-white px-3 py-2 text-sm outline-none focus:border-black dark:border-white/[.2] dark:bg-black dark:focus:border-white"
                />
                {errors.email && touched.email ? (
                  <p className="mt-1 text-sm text-red-600 dark:text-red-400">{errors.email}</p>
                ) : null}
              </div>

              <div>
                <label htmlFor="password" className="text-sm font-medium">
                  Contraseña
                </label>
                <Field
                  id="password"
                  name="password"
                  type="password"
                  autoComplete="current-password"
                  className="mt-1 w-full rounded-lg border border-black/[.12] bg-white px-3 py-2 text-sm outline-none focus:border-black dark:border-white/[.2] dark:bg-black dark:focus:border-white"
                />
                {errors.password && touched.password ? (
                  <p className="mt-1 text-sm text-red-600 dark:text-red-400">{errors.password}</p>
                ) : null}
              </div>

              {login.error ? (
                <p
                  role="alert"
                  className="rounded-lg border border-red-200 bg-red-50 px-3 py-2 text-sm text-red-700 dark:border-red-900/50 dark:bg-red-950/40 dark:text-red-300"
                >
                  {errorMessage(login.error)}
                </p>
              ) : null}

              <button
                type="submit"
                disabled={isSubmitting}
                className="w-full rounded-lg bg-foreground px-4 py-2.5 text-sm font-medium text-background transition-opacity hover:opacity-90 disabled:opacity-50"
              >
                {isSubmitting ? "Ingresando…" : "Ingresar"}
              </button>
            </Form>
          )}
        </Formik>

        <p className="mt-6 text-sm text-zinc-600 dark:text-zinc-400">
          ¿No tenés cuenta?{" "}
          <Link href="/register" className="font-medium underline underline-offset-4">
            Crear una cuenta
          </Link>
        </p>
      </div>
    </main>
  );
}
