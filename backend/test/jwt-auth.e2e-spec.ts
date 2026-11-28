import {
  Controller,
  Get,
  type INestApplication,
  Module,
  UseGuards,
} from '@nestjs/common';
import { JwtService } from '@nestjs/jwt';
import request from 'supertest';
import type { App } from 'supertest/types.js';
import { AppModule } from '../src/app.module.js';
import type { AuthenticatedUser } from '../src/common/auth/authenticated-user.js';
import { CurrentUser } from '../src/common/auth/current-user.decorator.js';
import { JwtAuthGuard } from '../src/common/auth/jwt-auth.guard.js';
import { createTestApp } from './helpers/create-test-app.js';

// Controlador solo de prueba, en un módulo que no importa AuthModule:
// así se comprueba que el guard funciona desde cualquier módulo.
@Controller('probe-auth')
class ProbeAuthController {
  @Get()
  @UseGuards(JwtAuthGuard)
  whoAmI(@CurrentUser() user: AuthenticatedUser) {
    return user;
  }
}

@Module({ controllers: [ProbeAuthController] })
class ProbeAuthModule {}

describe('JwtAuthGuard y @CurrentUser() por HTTP', () => {
  let app: INestApplication<App>;
  let token: string;

  beforeAll(async () => {
    app = await createTestApp({ imports: [AppModule, ProbeAuthModule] });
    token = await app
      .get(JwtService)
      .signAsync({ sub: 'user-1', email: 'ana@example.com' });
  });

  afterAll(async () => {
    await app.close();
  });

  const probe = () => request(app.getHttpServer()).get('/api/v1/probe-auth');

  it('con un token válido entrega el usuario al controlador', async () => {
    const response = await probe()
      .set('Authorization', `Bearer ${token}`)
      .expect(200);

    expect(response.body).toEqual({ id: 'user-1', email: 'ana@example.com' });
  });

  it.each([
    ['sin cabecera Authorization', undefined],
    ['con un token alterado', 'Bearer abc.def.ghi'],
    ['con un esquema que no es Bearer', 'Basic dXNlcjpwYXNz'],
  ])('%s → 401 UNAUTHORIZED en formato problem', async (_case, header) => {
    const pending = probe();
    if (header) pending.set('Authorization', header);
    const response = await pending.expect(401);

    expect(response.headers['content-type']).toContain(
      'application/problem+json',
    );
    expect(response.body).toMatchObject({
      status: 401,
      code: 'UNAUTHORIZED',
      title: 'Unauthorized',
    });
  });
});
