"use client";

import { Field, Form, Formik } from "formik";
import { errorMessage } from "@/lib/presentation/error-message";
import { toFormikErrors } from "@/lib/presentation/validation/formik";
import { petSchema, type PetValues } from "@/lib/presentation/validation/pet";

interface PetFormProps {
  initialValues: PetValues;
  submitLabel: string;
  error?: unknown;
  onSubmit: (values: PetValues) => Promise<void>;
}

const inputClassName =
  "mt-1 w-full rounded-lg border border-black/[.12] bg-white px-3 py-2 text-sm outline-none focus:border-black dark:border-white/[.2] dark:bg-black dark:focus:border-white";

const fieldErrorClassName = "mt-1 text-sm text-red-600 dark:text-red-400";

export function PetForm({ initialValues, submitLabel, error, onSubmit }: PetFormProps) {
  return (
    <Formik
      initialValues={initialValues}
      validate={(values) => {
        const result = petSchema.safeParse(values);
        return result.success ? {} : toFormikErrors<PetValues>(result.error);
      }}
      onSubmit={async (values) => {
        await onSubmit(values);
      }}
    >
      {({ errors, touched, isSubmitting }) => (
        <Form className="space-y-4" noValidate>
          <div>
            <label htmlFor="name" className="text-sm font-medium">
              Nombre
            </label>
            <Field id="name" name="name" type="text" className={inputClassName} />
            {errors.name && touched.name ? (
              <p className={fieldErrorClassName}>{errors.name}</p>
            ) : null}
          </div>

          <div>
            <label htmlFor="species" className="text-sm font-medium">
              Especie
            </label>
            <Field as="select" id="species" name="species" className={inputClassName}>
              <option value="dog">Perro</option>
              <option value="cat">Gato</option>
              <option value="other">Otro</option>
            </Field>
            {errors.species && touched.species ? (
              <p className={fieldErrorClassName}>{errors.species}</p>
            ) : null}
          </div>

          <div>
            <label htmlFor="breed" className="text-sm font-medium">
              Raza <span className="font-normal text-zinc-500">(opcional)</span>
            </label>
            <Field id="breed" name="breed" type="text" className={inputClassName} />
            {errors.breed && touched.breed ? (
              <p className={fieldErrorClassName}>{errors.breed}</p>
            ) : null}
          </div>

          <div>
            <label htmlFor="birthDate" className="text-sm font-medium">
              Fecha de nacimiento{" "}
              <span className="font-normal text-zinc-500">(dd/mm/yyyy, opcional)</span>
            </label>
            <Field
              id="birthDate"
              name="birthDate"
              type="text"
              inputMode="numeric"
              placeholder="dd/mm/yyyy"
              pattern="\d{2}/\d{2}/\d{4}"
              maxLength={10}
              autoComplete="off"
              className={inputClassName}
            />
            {errors.birthDate && touched.birthDate ? (
              <p className={fieldErrorClassName}>{errors.birthDate}</p>
            ) : null}
          </div>

          <div>
            <label htmlFor="photoUrl" className="text-sm font-medium">
              Foto <span className="font-normal text-zinc-500">(URL opcional)</span>
            </label>
            <Field
              id="photoUrl"
              name="photoUrl"
              type="url"
              placeholder="https://…"
              className={inputClassName}
            />
            {errors.photoUrl && touched.photoUrl ? (
              <p className={fieldErrorClassName}>{errors.photoUrl}</p>
            ) : null}
          </div>

          {error ? (
            <p
              role="alert"
              className="rounded-lg border border-red-200 bg-red-50 px-3 py-2 text-sm text-red-700 dark:border-red-900/50 dark:bg-red-950/40 dark:text-red-300"
            >
              {errorMessage(error)}
            </p>
          ) : null}

          <button
            type="submit"
            disabled={isSubmitting}
            className="w-full rounded-lg bg-foreground px-4 py-2.5 text-sm font-medium text-background transition-opacity hover:opacity-90 disabled:opacity-50"
          >
            {isSubmitting ? "Guardando…" : submitLabel}
          </button>
        </Form>
      )}
    </Formik>
  );
}
