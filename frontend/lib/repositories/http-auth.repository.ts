import type { AuthTokenDto, UserDto } from "@/lib/dto";
import type { AuthToken, User } from "@/lib/entities";
import { apiFetch } from "@/lib/http-client";
import { toAuthToken, toUser } from "@/lib/mappers";
import type { AuthRepository, LoginInput, RegisterInput } from "./auth.repository";

export class HttpAuthRepository implements AuthRepository {
  async register(input: RegisterInput): Promise<AuthToken> {
    const dto = await apiFetch<AuthTokenDto>("/auth/register", {
      method: "POST",
      body: input,
    });
    return toAuthToken(dto);
  }

  async login(input: LoginInput): Promise<AuthToken> {
    const dto = await apiFetch<AuthTokenDto>("/auth/login", {
      method: "POST",
      body: input,
    });
    return toAuthToken(dto);
  }

  async me(): Promise<User> {
    const dto = await apiFetch<UserDto>("/auth/me");
    return toUser(dto);
  }
}
