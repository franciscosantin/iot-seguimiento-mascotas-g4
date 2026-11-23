import type { ExecutionContext } from '@nestjs/common';
import { JwtService } from '@nestjs/jwt';
import { AppProblemException } from '../errors/app-problem.exception.js';
import { JwtAuthGuard } from './jwt-auth.guard.js';

const SECRET = 'a'.repeat(32);
const payload = { sub: 'user-1', email: 'ana@example.com' };

function contextFor(authorization?: string) {
  const request: { headers: Record<string, string>; user?: unknown } = {
    headers: authorization ? { authorization } : {},
  };
  const context = {
    switchToHttp: () => ({ getRequest: () => request }),
  } as ExecutionContext;
  return { request, context };
}

describe('JwtAuthGuard', () => {
  const jwtService = new JwtService({ secret: SECRET });
  const guard = new JwtAuthGuard(jwtService);

  const expectUnauthorized = async (authorization?: string) => {
    const { context } = contextFor(authorization);
    const error = await guard.canActivate(context).catch((e: unknown) => e);

    expect(error).toBeInstanceOf(AppProblemException);
    expect((error as AppProblemException).getStatus()).toBe(401);
    expect((error as AppProblemException).code).toBe('UNAUTHORIZED');
  };

  it('acepta un token válido y deja el usuario en request.user', async () => {
    const token = await jwtService.signAsync(payload);
    const { request, context } = contextFor(`Bearer ${token}`);

    await expect(guard.canActivate(context)).resolves.toBe(true);
    expect(request.user).toEqual({ id: 'user-1', email: 'ana@example.com' });
  });

  it('rechaza un pedido sin cabecera Authorization', async () => {
    await expectUnauthorized();
  });

  it('rechaza un esquema que no es Bearer', async () => {
    const token = await jwtService.signAsync(payload);

    await expectUnauthorized(`Basic ${token}`);
  });

  it('rechaza un token firmado con otro secreto', async () => {
    const other = new JwtService({ secret: 'b'.repeat(32) });

    await expectUnauthorized(`Bearer ${await other.signAsync(payload)}`);
  });

  it.each([
    ['sin sub', { email: 'ana@example.com' }],
    ['sin email', { sub: 'user-1' }],
  ])('rechaza un token bien firmado pero %s', async (_case, incomplete) => {
    const token = await jwtService.signAsync(incomplete);

    await expectUnauthorized(`Bearer ${token}`);
  });

  it('rechaza un token vencido', async () => {
    const expired = await jwtService.signAsync({
      ...payload,
      exp: Math.floor(Date.now() / 1000) - 60,
    });

    await expectUnauthorized(`Bearer ${expired}`);
  });
});
