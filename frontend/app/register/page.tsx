"use client";

import { Field, Form, Formik } from "formik";
import Link from "next/link";
import { useRouter } from "next/navigation";
import { errorMessage } from "@/lib/presentation/error-message";
import { useRegister } from "@/lib/presentation/hooks/use-auth";
import {
  registerSchema,
  toFormikErrors,
  type RegisterValues,
} from "@/lib/presentation/validation/auth";

const initialValues: RegisterValues = {
  name: "",
  email: "",
  password: "",
  confirmPassword: "",
  phone: "",
};

export default function RegisterPage() {
  const router = useRouter();
  const register = useRegister();

  return (
    <main className="flex flex-1 items-center justify-center px-4 py-10">
      <div className="w-full max-w-md rounded-2xl border border-black/[.08] bg-white p-8 shadow-sm dark:border-white/[.145] dark:bg-zinc-950">
        <h1 className="text-2xl font-semibold tracking-tight">Crear cuenta</h1>
        <p className="mt-2 text-sm text-zinc-600 dark:text-zinc-400">
          Registrate para empezar a seguir a tu mascota.
        </p>

        <Formik
          initialValues={initialValues}
          validate={(values) => {
            const result = registerSchema.safeParse(values);
            return result.success ? {} : toFormikErrors<RegisterValues>(result.error);
          }}
          onSubmit={async (values, helpers) => {
            try {
              await register.mutateAsync({
                name: values.name,
                email: values.email,
                password: values.password,
                phone: values.phone?.trim() || undefined,
              });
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
                <label htmlFor="name" className="text-sm font-medium">
                  Nombre
                </label>
                <Field
                  id="name"
                  name="name"
                  type="text"
                  autoComplete="name"
                  className="mt-1 w-full rounded-lg border border-black/[.12] bg-white px-3 py-2 text-sm outline-none focus:border-black dark:border-white/[.2] dark:bg-black dark:focus:border-white"
                />
                {errors.name && touched.name ? (
                  <p className="mt-1 text-sm text-red-600 dark:text-red-400">{errors.name}</p>
                ) : null}
              </div>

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
                  autoComplete="new-password"
                  className="mt-1 w-full rounded-lg border border-black/[.12] bg-white px-3 py-2 text-sm outline-none focus:border-black dark:border-white/[.2] dark:bg-black dark:focus:border-white"
                />
                {errors.password && touched.password ? (
                  <p className="mt-1 text-sm text-red-600 dark:text-red-400">{errors.password}</p>
                ) : null}
              </div>

              <div>
                <label htmlFor="confirmPassword" className="text-sm font-medium">
                  Repetir contraseña
                </label>
                <Field
                  id="confirmPassword"
                  name="confirmPassword"
                  type="password"
                  autoComplete="new-password"
                  className="mt-1 w-full rounded-lg border border-black/[.12] bg-white px-3 py-2 text-sm outline-none focus:border-black dark:border-white/[.2] dark:bg-black dark:focus:border-white"
                />
                {errors.confirmPassword && touched.confirmPassword ? (
                  <p className="mt-1 text-sm text-red-600 dark:text-red-400">
                    {errors.confirmPassword}
                  </p>
                ) : null}
              </div>

              <div>
                <label htmlFor="phone" className="text-sm font-medium">
                  Teléfono <span className="font-normal text-zinc-500">(opcional)</span>
                </label>
                <Field
                  id="phone"
                  name="phone"
                  type="tel"
                  autoComplete="tel"
                  className="mt-1 w-full rounded-lg border border-black/[.12] bg-white px-3 py-2 text-sm outline-none focus:border-black dark:border-white/[.2] dark:bg-black dark:focus:border-white"
                />
                {errors.phone && touched.phone ? (
                  <p className="mt-1 text-sm text-red-600 dark:text-red-400">{errors.phone}</p>
                ) : null}
              </div>

              {register.error ? (
                <p
                  role="alert"
                  className="rounded-lg border border-red-200 bg-red-50 px-3 py-2 text-sm text-red-700 dark:border-red-900/50 dark:bg-red-950/40 dark:text-red-300"
                >
                  {errorMessage(register.error)}
                </p>
              ) : null}

              <button
                type="submit"
                disabled={isSubmitting}
                className="w-full rounded-lg bg-foreground px-4 py-2.5 text-sm font-medium text-background transition-opacity hover:opacity-90 disabled:opacity-50"
              >
                {isSubmitting ? "Creando cuenta…" : "Crear cuenta"}
              </button>
            </Form>
          )}
        </Formik>

        <p className="mt-6 text-sm text-zinc-600 dark:text-zinc-400">
          ¿Ya tenés cuenta?{" "}
          <Link href="/login" className="font-medium underline underline-offset-4">
            Iniciar sesión
          </Link>
        </p>
      </div>
    </main>
  );
}
