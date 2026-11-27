import {
  type CanActivate,
  type ExecutionContext,
  HttpStatus,
  Injectable,
} from '@nestjs/common';
import { JwtService } from '@nestjs/jwt';
import type { Request } from 'express';
import { AppProblemException } from '../errors/app-problem.exception.js';
import type { AuthenticatedUser } from './authenticated-user.js';

/** Contenido del access token. */
export interface JwtPayload {
  sub: string;
  email: string;
}

/** Exige `Authorization: Bearer <token>` válido y deja el usuario en `request.user`. */
@Injectable()
export class JwtAuthGuard implements CanActivate {
  constructor(private readonly jwtService: JwtService) {}

  async canActivate(context: ExecutionContext): Promise<boolean> {
    const request = context
      .switchToHttp()
      .getRequest<Request & { user?: AuthenticatedUser }>();
    const [scheme, token] = request.headers.authorization?.split(' ') ?? [];

    try {
      if (scheme !== 'Bearer' || !token) throw new Error('missing token');
      const { sub, email } =
        await this.jwtService.verifyAsync<Partial<JwtPayload>>(token);
      // Sin `sub`, las consultas filtrarían por un usuario indefinido (es decir, por ninguno).
      if (typeof sub !== 'string' || typeof email !== 'string') {
        throw new Error('incomplete payload');
      }
      request.user = { id: sub, email };
      return true;
    } catch {
      throw new AppProblemException(
        HttpStatus.UNAUTHORIZED,
        'UNAUTHORIZED',
        'Missing or invalid access token',
      );
    }
  }
}
