import type { AuthSession, LoginInput, RegisterInput, User } from "@/lib/domain/entities";
import type { AuthRepository } from "@/lib/domain/ports/repositories";

/** Authentication operations. The port is injected; no framework or infra imports. */
export function createAuthUseCases(port: AuthRepository) {
  return {
    login: (input: LoginInput): Promise<AuthSession> => port.login(input),
    register: (input: RegisterInput): Promise<AuthSession> => port.register(input),
    me: (): Promise<User> => port.me(),
    logout: (): Promise<void> => port.logout(),
  };
}
