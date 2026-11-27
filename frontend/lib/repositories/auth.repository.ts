import type { AuthSession, User } from "@/lib/entities";

export interface RegisterInput {
  email: string;
  password: string;
  name: string;
  phone?: string;
}

export interface LoginInput {
  email: string;
  password: string;
}

/** Port for authentication. UI code depends on this, not on fetch or the backend. */
export interface AuthRepository {
  register(input: RegisterInput): Promise<AuthSession>;
  login(input: LoginInput): Promise<AuthSession>;
  me(): Promise<User>;
  logout(): Promise<void>;
}
