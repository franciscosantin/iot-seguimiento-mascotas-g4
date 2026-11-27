import type { INestApplication } from '@nestjs/common';
import request from 'supertest';
import type { App } from 'supertest/types.js';
import { createTestApp } from './helpers/create-test-app.js';

describe('GET /api/v1/capabilities', () => {
  let app: INestApplication<App>;

  beforeAll(async () => {
    app = await createTestApp();
  });

  afterAll(async () => {
    await app.close();
  });

  it('anuncia la variante del grupo sin pedir token', async () => {
    const response = await request(app.getHttpServer())
      .get('/api/v1/capabilities')
      .expect(200);

    expect(response.body).toEqual({
      apiVersion: '1',
      variants: ['find-and-guide'],
    });
  });

  it('responde con cabeceras CORS', async () => {
    const response = await request(app.getHttpServer())
      .get('/api/v1/capabilities')
      .set('Origin', 'http://localhost:3000');

    expect(response.headers['access-control-allow-origin']).toBe('*');
  });
});
