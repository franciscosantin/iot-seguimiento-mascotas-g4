import type { AuthSession, LoginInput, RegisterInput, User } from "@/lib/entities";

/** Port for authentication. Use cases depend on this, not on fetch or the backend. */
export interface AuthRepository {
  register(input: RegisterInput): Promise<AuthSession>;
  login(input: LoginInput): Promise<AuthSession>;
  me(): Promise<User>;
  logout(): Promise<void>;
}
