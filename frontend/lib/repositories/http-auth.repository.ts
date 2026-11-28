import {
  emptyResponseSchema,
  sessionDtoSchema,
  userDtoSchema,
} from "@/lib/dto";
import type { AuthSession, LoginInput, RegisterInput, User } from "@/lib/entities";
import { apiFetch } from "@/lib/http-client";
import { toAuthSession, toUser } from "@/lib/mappers";
import type { AuthRepository } from "@/lib/ports/repositories";

export class HttpAuthRepository implements AuthRepository {
  async register(input: RegisterInput): Promise<AuthSession> {
    const dto = await apiFetch("/auth/register", sessionDtoSchema, {
      method: "POST",
      body: input,
    });
    return toAuthSession(dto);
  }

  async login(input: LoginInput): Promise<AuthSession> {
    const dto = await apiFetch("/auth/login", sessionDtoSchema, {
      method: "POST",
      body: input,
    });
    return toAuthSession(dto);
  }

  async me(): Promise<User> {
    const dto = await apiFetch("/auth/me", userDtoSchema);
    return toUser(dto);
  }

  async logout(): Promise<void> {
    await apiFetch("/auth/logout", emptyResponseSchema, { method: "POST" });
  }
}
