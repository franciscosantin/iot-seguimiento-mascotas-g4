import type { AuthToken, User } from "@/lib/entities";
import type { AuthRepository } from "./auth.repository";

const user: User = {
  id: "fake-user",
  email: "demo@example.com",
  name: "Demo User",
  phone: null,
};

const token: AuthToken = {
  accessToken: "fake-access-token",
  tokenType: "Bearer",
  expiresIn: 3600,
  user,
};

/** In-memory adapter for tests. No network, deterministic data. */
export class FakeAuthRepository implements AuthRepository {
  async register(): Promise<AuthToken> {
    return token;
  }

  async login(): Promise<AuthToken> {
    return token;
  }

  async me(): Promise<User> {
    return user;
  }
}
