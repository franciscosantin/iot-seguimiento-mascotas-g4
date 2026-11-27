import type { SessionDto, UserDto } from "@/lib/dto";
import type { AuthSession, User } from "@/lib/entities";
import { apiFetch } from "@/lib/http-client";
import { toAuthSession, toUser } from "@/lib/mappers";
import type { AuthRepository, LoginInput, RegisterInput } from "./auth.repository";

export class HttpAuthRepository implements AuthRepository {
  async register(input: RegisterInput): Promise<AuthSession> {
    const dto = await apiFetch<SessionDto>("/auth/register", {
      method: "POST",
      body: input,
    });
    return toAuthSession(dto);
  }

  async login(input: LoginInput): Promise<AuthSession> {
    const dto = await apiFetch<SessionDto>("/auth/login", {
      method: "POST",
      body: input,
    });
    return toAuthSession(dto);
  }

  async me(): Promise<User> {
    const dto = await apiFetch<UserDto>("/auth/me");
    return toUser(dto);
  }

  async logout(): Promise<void> {
    await apiFetch<void>("/auth/logout", { method: "POST" });
  }
}
