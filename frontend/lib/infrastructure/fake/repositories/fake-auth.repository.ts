import type { AuthSession, User } from "@/lib/domain/entities";
import type { AuthRepository } from "@/lib/domain/ports/repositories";

const user: User = {
  id: "fake-user",
  email: "demo@example.com",
  name: "Demo User",
  phone: null,
};

const session: AuthSession = {
  tokenType: "Bearer",
  expiresIn: 3600,
  user,
};

/** In-memory adapter for tests. No network, deterministic data. */
export class FakeAuthRepository implements AuthRepository {
  async register(): Promise<AuthSession> {
    return session;
  }

  async login(): Promise<AuthSession> {
    return session;
  }

  async me(): Promise<User> {
    return user;
  }

  async logout(): Promise<void> {}
}
