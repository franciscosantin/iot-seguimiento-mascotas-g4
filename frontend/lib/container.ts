import type { AuthRepository } from "@/lib/repositories/auth.repository";
import { HttpAuthRepository } from "@/lib/repositories/http-auth.repository";
import { FakeAuthRepository } from "./repositories/fake-auth.repository";

/** Composition root: the presentation layer receives ports, not concrete adapters. */
export const authRepository: AuthRepository = new HttpAuthRepository();
