import type { INestApplication } from '@nestjs/common';
import request from 'supertest';
import type { App } from 'supertest/types.js';
import { createTestApp } from './helpers/create-test-app.js';

describe('Swagger / OpenAPI', () => {
  let app: INestApplication<App>;
  let document: {
    paths: Record<string, Record<string, unknown>>;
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

  it('documenta GET /api/v1/capabilities', () => {
    expect(document.paths['/api/v1/capabilities'].get).toBeDefined();
  });

  it('sirve la interfaz en /api/docs', async () => {
    const response = await request(app.getHttpServer())
      .get('/api/docs')
      .redirects(1)
      .expect(200);

    expect(response.headers['content-type']).toContain('text/html');
  });
});
