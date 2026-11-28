import type { INestApplication } from '@nestjs/common';
import request from 'supertest';
import type { App } from 'supertest/types.js';
import { createTestApp } from './helpers/create-test-app.js';

interface Operation {
  responses: Record<string, unknown>;
  security?: Record<string, unknown>[];
  'x-variant'?: string;
}

// Operaciones del contrato completo (14 comunes + 2 variante find-and-guide):
// [método, ruta, código de éxito, requiere Bearer, variante o null].
const operations: [string, string, string, boolean, string | null][] = [
  ['get', '/api/v1/capabilities', '200', false, null],
  ['post', '/api/v1/auth/register', '201', false, null],
  ['post', '/api/v1/auth/login', '200', false, null],
  ['get', '/api/v1/auth/me', '200', true, null],
  ['get', '/api/v1/pets', '200', true, null],
  ['post', '/api/v1/pets', '201', true, null],
  ['get', '/api/v1/pets/{petId}', '200', true, null],
  ['patch', '/api/v1/pets/{petId}', '200', true, null],
  ['delete', '/api/v1/pets/{petId}', '204', true, null],
  ['post', '/api/v1/pairing-codes', '201', true, null],
  ['get', '/api/v1/devices', '200', true, null],
  ['put', '/api/v1/pets/{petId}/device', '200', true, null],
  ['delete', '/api/v1/pets/{petId}/device', '204', true, null],
  ['post', '/api/v1/embed-token', '200', true, null],
  ['post', '/api/v1/pets/{petId}/find-me', '202', true, 'find-and-guide'],
  [
    'get',
    '/api/v1/pets/{petId}/commands/{commandId}',
    '200',
    true,
    'find-and-guide',
  ],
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
    (method, path, status, bearer, variant) => {
      const operation = document.paths[path]?.[method];

      expect(operation).toBeDefined();
      expect(operation.responses).toHaveProperty(status);
      expect(operation.security ?? []).toEqual(bearer ? [{ bearer: [] }] : []);
      if (variant) {
        expect(operation['x-variant']).toBe(variant);
      }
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
