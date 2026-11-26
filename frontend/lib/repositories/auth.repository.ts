import type { AuthToken, User } from "@/lib/entities";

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
  register(input: RegisterInput): Promise<AuthToken>;
  login(input: LoginInput): Promise<AuthToken>;
  me(): Promise<User>;
}
