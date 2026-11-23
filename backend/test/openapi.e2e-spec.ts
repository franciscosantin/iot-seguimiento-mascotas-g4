import type { INestApplication } from '@nestjs/common';
import request from 'supertest';
import type { App } from 'supertest/types.js';
import { createTestApp } from './helpers/create-test-app.js';

interface Operation {
  responses: Record<string, unknown>;
  security?: Record<string, unknown>[];
}

// Operaciones de Dev A según el contrato: [método, ruta, código de éxito, requiere Bearer].
const operations: [string, string, string, boolean][] = [
  ['get', '/api/v1/capabilities', '200', false],
  ['post', '/api/v1/auth/register', '201', false],
  ['post', '/api/v1/auth/login', '200', false],
  ['get', '/api/v1/auth/me', '200', true],
  ['get', '/api/v1/pets', '200', true],
  ['post', '/api/v1/pets', '201', true],
  ['get', '/api/v1/pets/{petId}', '200', true],
  ['patch', '/api/v1/pets/{petId}', '200', true],
  ['delete', '/api/v1/pets/{petId}', '204', true],
];

describe('Swagger / OpenAPI', () => {
  let app: INestApplication<App>;
  let document: {
    paths: Record<string, Record<string, Operation>>;
    components: { securitySchemes: Record<string, unknown> };
  };

  beforeAll(async () => {
    app = await createTestApp();
    const response = await request(app.getHttpServer())
      .get('/api/docs-json')
      .expect(200);
    document = response.body;
  });

  afterAll(async () => {
    await app.close();
  });

  it('declara el esquema de seguridad Bearer JWT', () => {
    expect(document.components.securitySchemes.bearer).toMatchObject({
      type: 'http',
      scheme: 'bearer',
    });
  });

  it.each(operations)(
    'documenta %s %s con respuesta %s',
    (method, path, status, bearer) => {
      const operation = document.paths[path]?.[method];

      expect(operation).toBeDefined();
      expect(operation.responses).toHaveProperty(status);
      expect(operation.security ?? []).toEqual(bearer ? [{ bearer: [] }] : []);
    },
  );

  it('sirve la interfaz en /api/docs', async () => {
    const response = await request(app.getHttpServer())
      .get('/api/docs')
      .redirects(1)
      .expect(200);

    expect(response.headers['content-type']).toContain('text/html');
  });
});
