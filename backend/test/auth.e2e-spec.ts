import type { INestApplication } from '@nestjs/common';
import { JwtService } from '@nestjs/jwt';
import request from 'supertest';
import type { App } from 'supertest/types.js';
import { PrismaService } from '../src/database/prisma.service.js';
import { createTestApp, resetDatabase } from './helpers/create-test-app.js';

const ana = { email: 'ana@example.com', password: 'secreto123', name: 'Ana' };

describe('Autenticación (/api/v1/auth)', () => {
  let app: INestApplication<App>;

  beforeAll(async () => {
    app = await createTestApp();
  });

  beforeEach(async () => {
    await resetDatabase(app);
  });

  afterAll(async () => {
    await app.close();
  });

  const api = () => request(app.getHttpServer());
  const register = (body: object = ana) =>
    api().post('/api/v1/auth/register').send(body);
  const login = (body: object) => api().post('/api/v1/auth/login').send(body);
  const me = (authorization?: string) => {
    const pending = api().get('/api/v1/auth/me');
    return authorization ? pending.set('Authorization', authorization) : pending;
  };

  describe('POST /auth/register', () => {
    it('crea el usuario y responde 201 con un AuthToken', async () => {
      const response = await register().expect(201);

      expect(response.body).toEqual({
        accessToken: expect.any(String),
        tokenType: 'Bearer',
        expiresIn: 3600,
      });
    });

    it('guarda la contraseña hasheada con bcrypt', async () => {
      await register().expect(201);

      const user = await app
        .get(PrismaService)
        .user.findUniqueOrThrow({ where: { email: ana.email } });
      expect(user.passwordHash).toMatch(/^\$2[aby]\$/);
      expect(user.passwordHash).not.toContain(ana.password);
    });

    it('responde 409 EMAIL_ALREADY_EXISTS si el email ya existe', async () => {
      await register().expect(201);

      const response = await register().expect(409);

      expect(response.headers['content-type']).toContain(
        'application/problem+json',
      );
      expect(response.body).toMatchObject({
        status: 409,
        code: 'EMAIL_ALREADY_EXISTS',
      });
    });

    it('trata el email sin distinguir mayúsculas', async () => {
      await register().expect(201);

      const response = await register({
        ...ana,
        email: 'ANA@Example.com',
      }).expect(409);

      expect(response.body.code).toBe('EMAIL_ALREADY_EXISTS');
    });

    it('ante dos registros simultáneos del mismo email, crea uno solo', async () => {
      const responses = await Promise.all([register(), register()]);

      const statuses = responses.map((response) => response.status);
      expect(statuses.sort((a, b) => a - b)).toEqual([201, 409]);
      expect(await app.get(PrismaService).user.count()).toBe(1);
    });

    it('responde 400 con errors[] si la contraseña tiene menos de 8 caracteres', async () => {
      const response = await register({ ...ana, password: '1234567' }).expect(
        400,
      );

      expect(response.body.code).toBe('VALIDATION_ERROR');
      expect(response.body.errors).toEqual([
        { field: 'password', message: expect.any(String) },
      ]);
    });

    it.each([
      ['sin name', { email: ana.email, password: ana.password }],
      ['con email mal formado', { ...ana, email: 'no-es-un-email' }],
      ['con contraseña de más de 72 caracteres', { ...ana, password: 'a'.repeat(73) }],
    ])('responde 400 VALIDATION_ERROR %s', async (_case, body) => {
      const response = await register(body).expect(400);

      expect(response.body.code).toBe('VALIDATION_ERROR');
    });

    it('ignora los campos extra del body', async () => {
      await register({ ...ana, role: 'admin', id: 'forzado' }).expect(201);

      const user = await app
        .get(PrismaService)
        .user.findUniqueOrThrow({ where: { email: ana.email } });
      expect(user.id).not.toBe('forzado');
      expect(user).not.toHaveProperty('role');
    });
  });

  describe('POST /auth/login', () => {
    beforeEach(async () => {
      await register().expect(201);
    });

    it('responde 200 (no 201) con un AuthToken', async () => {
      const response = await login({
        email: ana.email,
        password: ana.password,
      }).expect(200);

      expect(response.body).toEqual({
        accessToken: expect.any(String),
        tokenType: 'Bearer',
        expiresIn: 3600,
      });
    });

    it('emite un token que vence a los expiresIn segundos', async () => {
      const { body: token } = await login({
        email: ana.email,
        password: ana.password,
      }).expect(200);

      const { iat, exp } = app
        .get(JwtService)
        .decode<{ iat: number; exp: number }>(token.accessToken);
      expect(exp - iat).toBe(token.expiresIn);
    });

    it('acepta el email con mayúsculas', async () => {
      await login({ email: 'ANA@example.com', password: ana.password }).expect(
        200,
      );
    });

    it.each([
      ['contraseña incorrecta', { email: ana.email, password: 'incorrecta' }],
      ['email inexistente', { email: 'nadie@example.com', password: ana.password }],
    ])('responde 401 INVALID_CREDENTIALS con %s', async (_case, body) => {
      const response = await login(body).expect(401);

      expect(response.headers['content-type']).toContain(
        'application/problem+json',
      );
      expect(response.body).toMatchObject({
        status: 401,
        code: 'INVALID_CREDENTIALS',
      });
    });

    it('responde 400 VALIDATION_ERROR si falta la contraseña', async () => {
      const response = await login({ email: ana.email }).expect(400);

      expect(response.body.code).toBe('VALIDATION_ERROR');
    });
  });

  describe('GET /auth/me', () => {
    it('devuelve el perfil con el token del registro', async () => {
      const { body: token } = await register({
        ...ana,
        phone: '2235550000',
      }).expect(201);

      const response = await me(`Bearer ${token.accessToken}`).expect(200);

      expect(response.body).toEqual({
        id: expect.any(String),
        email: 'ana@example.com',
        name: 'Ana',
        phone: '2235550000',
      });
    });

    it('devuelve el perfil con el token del login, con phone en null', async () => {
      await register().expect(201);
      const { body: token } = await login({
        email: ana.email,
        password: ana.password,
      }).expect(200);

      const response = await me(`Bearer ${token.accessToken}`).expect(200);

      expect(response.body.phone).toBeNull();
      expect(JSON.stringify(response.body)).not.toMatch(/password/i);
    });

    it.each([
      ['sin token', undefined],
      ['con un token alterado', 'Bearer abc.def.ghi'],
      ['con esquema Basic', 'Basic dXNlcjpwYXNz'],
    ])('responde 401 UNAUTHORIZED %s', async (_case, authorization) => {
      const response = await me(authorization).expect(401);

      expect(response.headers['content-type']).toContain(
        'application/problem+json',
      );
      expect(response.body.code).toBe('UNAUTHORIZED');
    });

    it('responde 401 si el usuario del token fue borrado', async () => {
      const { body: token } = await register().expect(201);
      await resetDatabase(app);

      const response = await me(`Bearer ${token.accessToken}`).expect(401);

      expect(response.body.code).toBe('UNAUTHORIZED');
    });
  });
});
