import type { INestApplication } from '@nestjs/common';
import request from 'supertest';
import type { App } from 'supertest/types.js';
import { PetsService } from '../src/pets/pets.service.js';
import { createTestApp, resetDatabase } from './helpers/create-test-app.js';

const michi = { name: 'Michi', species: 'cat' };

describe('Mascotas (/api/v1/pets)', () => {
  let app: INestApplication<App>;
  let ana: { id: string; auth: string };
  let beto: { id: string; auth: string };

  const api = () => request(app.getHttpServer());

  const newUser = async (email: string) => {
    const { body: token } = await api()
      .post('/api/v1/auth/register')
      .send({ email, password: 'secreto123', name: email })
      .expect(201);
    const auth = `Bearer ${token.accessToken}`;
    const { body: user } = await api()
      .get('/api/v1/auth/me')
      .set('Authorization', auth)
      .expect(200);
    return { id: user.id as string, auth };
  };

  const createPet = async (auth: string, body: object = michi) => {
    const response = await api()
      .post('/api/v1/pets')
      .set('Authorization', auth)
      .send(body)
      .expect(201);
    return response.body;
  };

  beforeAll(async () => {
    app = await createTestApp();
  });

  beforeEach(async () => {
    await resetDatabase(app);
    ana = await newUser('ana@example.com');
    beto = await newUser('beto@example.com');
  });

  afterAll(async () => {
    await app.close();
  });

  describe('POST /pets', () => {
    it('crea la mascota y responde 201 con el modelo Pet', async () => {
      const pet = await createPet(ana.auth, {
        ...michi,
        breed: 'Siamés',
        birthDate: '2021-03-04',
        photoUrl: 'https://example.com/michi.jpg',
      });

      expect(pet).toEqual({
        id: expect.stringMatching(/^[0-9a-f-]{36}$/),
        name: 'Michi',
        species: 'cat',
        breed: 'Siamés',
        birthDate: '2021-03-04',
        photoUrl: 'https://example.com/michi.jpg',
        deviceId: null,
        createdAt: expect.stringMatching(/^\d{4}-\d{2}-\d{2}T.*Z$/),
        updatedAt: expect.stringMatching(/^\d{4}-\d{2}-\d{2}T.*Z$/),
      });
    });

    it('deja en null los opcionales que no se envían', async () => {
      const pet = await createPet(ana.auth);

      expect(pet).toMatchObject({
        breed: null,
        birthDate: null,
        photoUrl: null,
        deviceId: null,
      });
    });

    it('guarda el día de birthDate tal como lo escribió el cliente', async () => {
      const pet = await createPet(ana.auth, {
        ...michi,
        birthDate: '2020-05-17T23:30:00-03:00',
      });

      expect(pet.birthDate).toBe('2020-05-17');
    });

    it('ignora los campos extra, incluido deviceId', async () => {
      const pet = await createPet(ana.auth, {
        ...michi,
        deviceId: 'dev-1',
        userId: beto.id,
        extra: 'de otro grupo',
      });

      expect(pet.deviceId).toBeNull();
      expect(pet).not.toHaveProperty('extra');
      await api()
        .get(`/api/v1/pets/${pet.id}`)
        .set('Authorization', ana.auth)
        .expect(200);
    });

    it.each([
      ['sin name', { species: 'cat' }],
      ['sin species', { name: 'Michi' }],
      ['con name vacío', { name: '', species: 'cat' }],
      ['con birthDate que no es una fecha', { ...michi, birthDate: 'ayer' }],
      ['con birthDate inexistente', { ...michi, birthDate: '2021-02-30' }],
      ['con birthDate sin día', { ...michi, birthDate: '2021-W10' }],
    ])('responde 400 VALIDATION_ERROR %s', async (_case, body) => {
      const response = await api()
        .post('/api/v1/pets')
        .set('Authorization', ana.auth)
        .send(body)
        .expect(400);

      expect(response.body.code).toBe('VALIDATION_ERROR');
      expect(response.body.errors[0]).toEqual({
        field: expect.any(String),
        message: expect.any(String),
      });
    });
  });

  describe('GET /pets', () => {
    const list = (auth: string, query = '') =>
      api().get(`/api/v1/pets${query}`).set('Authorization', auth);

    it('devuelve una lista vacía con total 0', async () => {
      const response = await list(ana.auth).expect(200);

      expect(response.body).toEqual({
        data: [],
        meta: { page: 1, limit: 20, total: 0 },
      });
    });

    it('pagina sin repetir ni perder mascotas', async () => {
      for (const name of ['Uno', 'Dos', 'Tres']) {
        await createPet(ana.auth, { name, species: 'dog' });
      }

      const first = await list(ana.auth, '?page=1&limit=2').expect(200);
      const second = await list(ana.auth, '?page=2&limit=2').expect(200);

      expect(first.body.meta).toEqual({ page: 1, limit: 2, total: 3 });
      expect(second.body.meta).toEqual({ page: 2, limit: 2, total: 3 });
      expect(first.body.data).toHaveLength(2);
      expect(second.body.data).toHaveLength(1);
      const names = [...first.body.data, ...second.body.data].map(
        (pet: { name: string }) => pet.name,
      );
      expect(names.sort()).toEqual(['Dos', 'Tres', 'Uno']);
    });

    it('lista solo las mascotas del usuario autenticado', async () => {
      await createPet(ana.auth, { name: 'De Ana', species: 'cat' });
      await createPet(beto.auth, { name: 'De Beto', species: 'dog' });

      const response = await list(beto.auth).expect(200);

      expect(response.body.meta.total).toBe(1);
      expect(response.body.data).toHaveLength(1);
      expect(response.body.data[0].name).toBe('De Beto');
    });

    it.each(['?limit=101', '?page=0', '?limit=abc'])(
      'responde 400 VALIDATION_ERROR con %s',
      async (query) => {
        const response = await list(ana.auth, query).expect(400);

        expect(response.body.code).toBe('VALIDATION_ERROR');
      },
    );
  });

  describe('GET /pets/:petId', () => {
    it('devuelve la mascota propia', async () => {
      const pet = await createPet(ana.auth);

      const response = await api()
        .get(`/api/v1/pets/${pet.id}`)
        .set('Authorization', ana.auth)
        .expect(200);

      expect(response.body).toEqual(pet);
    });

    it.each([
      ['inexistente', '00000000-0000-4000-8000-000000000000'],
      ['con un id que no es UUID', 'abc'],
    ])('responde 404 PET_NOT_FOUND ante una mascota %s', async (_case, id) => {
      const response = await api()
        .get(`/api/v1/pets/${id}`)
        .set('Authorization', ana.auth)
        .expect(404);

      expect(response.headers['content-type']).toContain(
        'application/problem+json',
      );
      expect(response.body).toMatchObject({
        status: 404,
        code: 'PET_NOT_FOUND',
      });
    });
  });

  describe('PATCH /pets/:petId', () => {
    const patch = (auth: string, id: string, body: object) =>
      api().patch(`/api/v1/pets/${id}`).set('Authorization', auth).send(body);

    it('modifica solo los campos enviados y actualiza updatedAt', async () => {
      const pet = await createPet(ana.auth, { ...michi, breed: 'Siamés' });
      await new Promise((resolve) => setTimeout(resolve, 10));

      const response = await patch(ana.auth, pet.id, {
        name: 'Michi II',
      }).expect(200);

      expect(response.body).toMatchObject({
        id: pet.id,
        name: 'Michi II',
        species: 'cat',
        breed: 'Siamés',
        createdAt: pet.createdAt,
      });
      expect(Date.parse(response.body.updatedAt)).toBeGreaterThan(
        Date.parse(pet.updatedAt),
      );
    });

    it('borra un campo opcional con null', async () => {
      const pet = await createPet(ana.auth, {
        ...michi,
        breed: 'Siamés',
        birthDate: '2021-03-04',
      });

      const response = await patch(ana.auth, pet.id, {
        breed: null,
        birthDate: null,
      }).expect(200);

      expect(response.body).toMatchObject({ breed: null, birthDate: null });
    });

    it('no permite cambiar deviceId ni vaciar name', async () => {
      const pet = await createPet(ana.auth);

      const response = await patch(ana.auth, pet.id, {
        deviceId: 'dev-1',
        name: null,
      }).expect(200);

      expect(response.body).toMatchObject({ deviceId: null, name: 'Michi' });
    });

    it('responde 400 VALIDATION_ERROR con un valor inválido', async () => {
      const pet = await createPet(ana.auth);

      const response = await patch(ana.auth, pet.id, { name: '' }).expect(400);

      expect(response.body.code).toBe('VALIDATION_ERROR');
    });

    it('responde 404 PET_NOT_FOUND ante una mascota inexistente', async () => {
      const response = await patch(ana.auth, 'abc', { name: 'X' }).expect(404);

      expect(response.body.code).toBe('PET_NOT_FOUND');
    });
  });

  describe('DELETE /pets/:petId', () => {
    const remove = (auth: string, id: string) =>
      api().delete(`/api/v1/pets/${id}`).set('Authorization', auth);

    it('responde 204 sin cuerpo y la mascota deja de existir', async () => {
      const pet = await createPet(ana.auth);

      const response = await remove(ana.auth, pet.id).expect(204);

      expect(response.body).toEqual({});
      await api()
        .get(`/api/v1/pets/${pet.id}`)
        .set('Authorization', ana.auth)
        .expect(404);
    });

    it('responde 404 PET_NOT_FOUND al repetir el borrado', async () => {
      const pet = await createPet(ana.auth);
      await remove(ana.auth, pet.id).expect(204);

      const response = await remove(ana.auth, pet.id).expect(404);

      expect(response.body.code).toBe('PET_NOT_FOUND');
    });

    it('responde 404 PET_NOT_FOUND con un id que no es UUID', async () => {
      const response = await remove(ana.auth, 'abc').expect(404);

      expect(response.body.code).toBe('PET_NOT_FOUND');
    });

    it('al borrar una mascota con collar, el dispositivo queda libre', async () => {
      // El endpoint de vinculación es de Dev B: acá se vincula por el service.
      const pets = app.get(PetsService);
      const withCollar = await createPet(ana.auth);
      const other = await createPet(beto.auth);
      await pets.setDevice(ana.id, withCollar.id, 'dev-1');

      await remove(ana.auth, withCollar.id).expect(204);

      const relinked = await pets.setDevice(beto.id, other.id, 'dev-1');
      expect(relinked.deviceId).toBe('dev-1');
    });
  });

  describe('aislamiento entre usuarios', () => {
    it.each([
      ['GET', 'get'],
      ['PATCH', 'patch'],
      ['DELETE', 'delete'],
    ] as const)(
      '%s sobre una mascota ajena responde 404 PET_NOT_FOUND y no la modifica',
      async (_name, method) => {
        const pet = await createPet(ana.auth);

        const response = await api()
          [method](`/api/v1/pets/${pet.id}`)
          .set('Authorization', beto.auth)
          .send(method === 'patch' ? { name: 'Robada' } : undefined)
          .expect(404);

        expect(response.body.code).toBe('PET_NOT_FOUND');
        const { body: intact } = await api()
          .get(`/api/v1/pets/${pet.id}`)
          .set('Authorization', ana.auth)
          .expect(200);
        expect(intact).toEqual(pet);
      },
    );
  });

  describe('sin token', () => {
    it.each([
      ['GET', 'get', '/api/v1/pets'],
      ['POST', 'post', '/api/v1/pets'],
      ['GET', 'get', '/api/v1/pets/abc'],
      ['PATCH', 'patch', '/api/v1/pets/abc'],
      ['DELETE', 'delete', '/api/v1/pets/abc'],
    ] as const)('%s %s%s responde 401 UNAUTHORIZED', async (_n, method, path) => {
      const response = await api()[method](path).expect(401);

      expect(response.headers['content-type']).toContain(
        'application/problem+json',
      );
      expect(response.body.code).toBe('UNAUTHORIZED');
    });
  });
});
