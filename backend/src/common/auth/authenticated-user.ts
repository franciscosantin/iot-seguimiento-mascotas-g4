/** Usuario del token, tal como lo deja `JwtAuthGuard` en `request.user`. */
export interface AuthenticatedUser {
  id: string;
  email: string;
}
