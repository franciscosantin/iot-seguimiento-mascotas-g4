import { z } from "zod";

export { toFormikErrors } from "./formik";

export const loginSchema = z.object({
  email: z.email("Ingresá un correo válido"),
  password: z.string().min(8, "La contraseña debe tener al menos 8 caracteres"),
});

export const registerSchema = z
  .object({
    name: z.string().trim().min(1, "El nombre es obligatorio"),
    email: z.email("Ingresá un correo válido"),
    password: z.string().min(8, "La contraseña debe tener al menos 8 caracteres"),
    confirmPassword: z.string().min(1, "Repetí la contraseña"),
    phone: z.string().trim().optional(),
  })
  .refine((values) => values.password === values.confirmPassword, {
    message: "Las contraseñas no coinciden",
    path: ["confirmPassword"],
  });

export type LoginValues = z.infer<typeof loginSchema>;
export type RegisterValues = z.infer<typeof registerSchema>;
