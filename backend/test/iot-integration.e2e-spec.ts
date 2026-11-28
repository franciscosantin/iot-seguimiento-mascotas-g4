import { type INestApplication } from '@nestjs/common';
import { Test } from '@nestjs/testing';
import { jest } from '@jest/globals';
import {
  type Command as OvenbirdCommand,
  type Device as OvenbirdDevice,
  OvenbirdAuthError,
  OvenbirdNotFoundError,
  OvenbirdRateLimitError,
} from '@ovenbird/node';
import { OvenbirdService } from '@ovenbird/node/nest';
import request from 'supertest';
import type { App } from 'supertest/types.js';
import { AppModule } from '../src/app.module.js';
import { setupApp } from '../src/common/setup-app.js';
import { resetDatabase } from './helpers/create-test-app.js';

function buildOvenbirdDevice(
  overrides: Partial<OvenbirdDevice> = {},
): OvenbirdDevice {
  return {
    deviceId: 'dev-1',
    productId: 'ob.lora.unit',
    uid: 'A1B2C3D4E5F6',
    name: 'Collar 01',
    online: true,
    lastSeenAt: new Date('2026-11-27T12:05:00.000Z'),
    createdAt: new Date('2026-11-27T12:05:00.000Z'),
    metadata: {},
    connection: 'ble-bridge',
    ...overrides,
  };
}

function buildOvenbirdCommand(
  overrides: Partial<OvenbirdCommand> = {},
): OvenbirdCommand {
  return {
    commandId: 'cmd-1',
    deviceId: 'dev-1',
    dps: { find_me: 10 },
    status: 'pending',
    createdAt: new Date('2026-11-27T12:00:00.000Z'),
    updatedAt: new Date('2026-11-27T12:00:00.000Z'),
    expiresAt: new Date('2026-11-27T12:05:30.000Z'),
    ...overrides,
  };
}

describe('Integración IoT (devices, embed-token, find-me)', () => {
  let app: INestApplication<App>;
  let ana: { id: string; auth: string };
  let beto: { id: string; auth: string };

  const ovenbirdMock = {
    pairing: {
      createCode: jest.fn<OvenbirdService['pairing']['createCode']>(),
    },
    devices: {
      list: jest.fn<OvenbirdService['devices']['list']>(),
      get: jest.fn<OvenbirdService['devices']['get']>(),
    },
    embed: {
      createToken: jest.fn<OvenbirdService['embed']['createToken']>(),
    },
    commands: {
      send: jest.fn<OvenbirdService['commands']['send']>(),
      get: jest.fn<OvenbirdService['commands']['get']>(),
    },
  };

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

  const createPet = async (auth: string, name = 'Michi') => {
    const { body } = await api()
      .post('/api/v1/pets')
      .set('Authorization', auth)
      .send({ name, species: 'cat' })
      .expect(201);
    return body as { id: string; deviceId: string | null };
  };

  beforeAll(async () => {
    const moduleRef = await Test.createTestingModule({
      imports: [AppModule],
    })
      .overrideProvider(OvenbirdService)
      .useValue(ovenbirdMock)
      .compile();

    app = moduleRef.createNestApplication<INestApplication<App>>();
    setupApp(app);
    await app.init();
  });

  beforeEach(async () => {
    jest.resetAllMocks();
    await resetDatabase(app);
    ana = await newUser('ana@example.com');
    beto = await newUser('beto@example.com');
  });

  afterAll(async () => {
    await app.close();
  });

  describe('POST /pairing-codes y GET /devices', () => {
    it('genera código de emparejamiento y muestra el dispositivo libre dentro de la ventana de 10 min solo al usuario que lo generó', async () => {
      const now = Date.now();
      const expiresAt = new Date(now + 10 * 60 * 1000);
      ovenbirdMock.pairing.createCode.mockResolvedValue({
        code: 'PAIR9999',
        expiresAt,
      });

      const pairRes = await api()
        .post('/api/v1/pairing-codes')
        .set('Authorization', ana.auth)
        .send({ label: 'Collar Ana' })
        .expect(201);

      expect(pairRes.body).toEqual({
        code: 'PAIR9999',
        expiresAt: expiresAt.toISOString(),
      });

      ovenbirdMock.devices.list.mockResolvedValue({
        items: [
          buildOvenbirdDevice({
            deviceId: 'dev-in-window',
            createdAt: new Date(now + 60 * 1000),
          }),
          buildOvenbirdDevice({
            deviceId: 'dev-old',
            createdAt: new Date(now - 60 * 60 * 1000),
          }),
        ],
      });

      const anaDevices = await api()
        .get('/api/v1/devices')
        .set('Authorization', ana.auth)
        .expect(200);

      expect(anaDevices.body.meta).toEqual({ page: 1, limit: 20, total: 1 });
      expect(anaDevices.body.data).toHaveLength(1);
      expect(anaDevices.body.data[0]).toMatchObject({
        deviceId: 'dev-in-window',
        petId: null,
      });

      const betoDevices = await api()
        .get('/api/v1/devices')
        .set('Authorization', beto.auth)
        .expect(200);

      expect(betoDevices.body.data).toEqual([]);
      expect(betoDevices.body.meta.total).toBe(0);
    });
  });

  describe('PUT y DELETE /pets/:petId/device', () => {
    it('vincula, respeta idempotencia, valida conflictos 409 y desvincula con 204', async () => {
      const petAna = await createPet(ana.auth, 'Michi');
      const petAna2 = await createPet(ana.auth, 'Firulais');
      const petBeto = await createPet(beto.auth, 'Rex');

      ovenbirdMock.devices.get.mockResolvedValue(
        buildOvenbirdDevice({ deviceId: 'dev-1' }),
      );

      // Vinculación inicial
      const linked = await api()
        .put(`/api/v1/pets/${petAna.id}/device`)
        .set('Authorization', ana.auth)
        .send({ deviceId: 'dev-1' })
        .expect(200);
      expect(linked.body.deviceId).toBe('dev-1');

      // Idempotente con mismo deviceId
      const idempotent = await api()
        .put(`/api/v1/pets/${petAna.id}/device`)
        .set('Authorization', ana.auth)
        .send({ deviceId: 'dev-1' })
        .expect(200);
      expect(idempotent.body.deviceId).toBe('dev-1');

      // Conflicto: mascota ya tiene otro deviceId
      ovenbirdMock.devices.get.mockResolvedValue(
        buildOvenbirdDevice({ deviceId: 'dev-2' }),
      );
      const petHasDevice = await api()
        .put(`/api/v1/pets/${petAna.id}/device`)
        .set('Authorization', ana.auth)
        .send({ deviceId: 'dev-2' })
        .expect(409);
      expect(petHasDevice.body.code).toBe('PET_ALREADY_HAS_DEVICE');

      // Conflicto: deviceId ya vinculado a otra mascota (del mismo o distinto usuario)
      ovenbirdMock.devices.get.mockResolvedValue(
        buildOvenbirdDevice({ deviceId: 'dev-1' }),
      );
      const alreadyLinked = await api()
        .put(`/api/v1/pets/${petAna2.id}/device`)
        .set('Authorization', ana.auth)
        .send({ deviceId: 'dev-1' })
        .expect(409);
      expect(alreadyLinked.body.code).toBe('DEVICE_ALREADY_LINKED');

      const alreadyLinkedOtherUser = await api()
        .put(`/api/v1/pets/${petBeto.id}/device`)
        .set('Authorization', beto.auth)
        .send({ deviceId: 'dev-1' })
        .expect(409);
      expect(alreadyLinkedOtherUser.body.code).toBe('DEVICE_ALREADY_LINKED');

      // Dispositivo inexistente en Ovenbird → 404
      ovenbirdMock.devices.get.mockRejectedValue(
        new OvenbirdNotFoundError(404, 'not_found', 'Missing'),
      );
      const missingDev = await api()
        .put(`/api/v1/pets/${petAna2.id}/device`)
        .set('Authorization', ana.auth)
        .send({ deviceId: 'dev-unknown' })
        .expect(404);
      expect(missingDev.body.code).toBe('DEVICE_NOT_FOUND');

      // Desvincular → 204
      await api()
        .delete(`/api/v1/pets/${petAna.id}/device`)
        .set('Authorization', ana.auth)
        .expect(204);

      const petAfter = await api()
        .get(`/api/v1/pets/${petAna.id}`)
        .set('Authorization', ana.auth)
        .expect(200);
      expect(petAfter.body.deviceId).toBeNull();
    });
  });

  describe('POST /embed-token', () => {
    it('devuelve 409 sin collares, 200 con collares propios y 403 con deviceId ajeno', async () => {
      const noDevices = await api()
        .post('/api/v1/embed-token')
        .set('Authorization', ana.auth)
        .send({})
        .expect(409);
      expect(noDevices.body.code).toBe('NO_LINKED_DEVICES');

      const petAna = await createPet(ana.auth);
      ovenbirdMock.devices.get.mockResolvedValue(
        buildOvenbirdDevice({ deviceId: 'dev-ana' }),
      );
      await api()
        .put(`/api/v1/pets/${petAna.id}/device`)
        .set('Authorization', ana.auth)
        .send({ deviceId: 'dev-ana' })
        .expect(200);

      const expiresAt = new Date('2026-11-27T12:15:00.000Z');
      ovenbirdMock.embed.createToken.mockResolvedValue({
        token: 'embed-tok',
        expiresAt,
      });

      const okRes = await api()
        .post('/api/v1/embed-token')
        .set('Authorization', ana.auth)
        .send({ ttlS: 900 })
        .expect(200);
      expect(okRes.body).toEqual({
        token: 'embed-tok',
        expiresAt: expiresAt.toISOString(),
      });

      const forbidden = await api()
        .post('/api/v1/embed-token')
        .set('Authorization', beto.auth)
        .send({ deviceIds: ['dev-ana'] })
        .expect(403);
      expect(forbidden.body.code).toBe('FORBIDDEN');
    });
  });

  describe('Variante find-and-guide (/find-me y /commands/:commandId)', () => {
    it('responde 409 sin collar, 202 al enviar find-me, 200 al consultar estado y 404 para otro usuario', async () => {
      const petAna = await createPet(ana.auth);

      // Sin collar → 409 PET_WITHOUT_DEVICE
      const withoutDevice = await api()
        .post(`/api/v1/pets/${petAna.id}/find-me`)
        .set('Authorization', ana.auth)
        .send({})
        .expect(409);
      expect(withoutDevice.body.code).toBe('PET_WITHOUT_DEVICE');

      // Vincular collar
      ovenbirdMock.devices.get.mockResolvedValue(
        buildOvenbirdDevice({ deviceId: 'dev-1' }),
      );
      await api()
        .put(`/api/v1/pets/${petAna.id}/device`)
        .set('Authorization', ana.auth)
        .send({ deviceId: 'dev-1' })
        .expect(200);

      // durationS fuera de rango → 400
      const invalid = await api()
        .post(`/api/v1/pets/${petAna.id}/find-me`)
        .set('Authorization', ana.auth)
        .send({ durationS: 61 })
        .expect(400);
      expect(invalid.body.code).toBe('VALIDATION_ERROR');

      // Envío válido (default durationS=10) → 202 Accepted
      ovenbirdMock.commands.send.mockResolvedValue(
        buildOvenbirdCommand({ commandId: 'cmd-1', status: 'pending' }),
      );
      const sent = await api()
        .post(`/api/v1/pets/${petAna.id}/find-me`)
        .set('Authorization', ana.auth)
        .send({})
        .expect(202);
      expect(sent.body).toEqual({
        commandId: 'cmd-1',
        petId: petAna.id,
        deviceId: 'dev-1',
        durationS: 10,
        status: 'pending',
        createdAt: '2026-11-27T12:00:00.000Z',
        expiresAt: '2026-11-27T12:05:30.000Z',
      });

      // Consultar estado → 200 OK
      ovenbirdMock.commands.get.mockResolvedValue(
        buildOvenbirdCommand({
          commandId: 'cmd-1',
          status: 'acked',
          updatedAt: new Date('2026-11-27T12:00:02.000Z'),
        }),
      );
      const status = await api()
        .get(`/api/v1/pets/${petAna.id}/commands/cmd-1`)
        .set('Authorization', ana.auth)
        .expect(200);
      expect(status.body).toEqual({
        commandId: 'cmd-1',
        petId: petAna.id,
        deviceId: 'dev-1',
        status: 'acked',
        detail: null,
        updatedAt: '2026-11-27T12:00:02.000Z',
      });

      // Otro usuario → 404 PET_NOT_FOUND
      const otherUser = await api()
        .get(`/api/v1/pets/${petAna.id}/commands/cmd-1`)
        .set('Authorization', beto.auth)
        .expect(404);
      expect(otherUser.body.code).toBe('PET_NOT_FOUND');

      // Comando inexistente → 404 COMMAND_NOT_FOUND
      const missingCmd = await api()
        .get(`/api/v1/pets/${petAna.id}/commands/cmd-unknown`)
        .set('Authorization', ana.auth)
        .expect(404);
      expect(missingCmd.body.code).toBe('COMMAND_NOT_FOUND');
    });
  });

  describe('traducción de errores de Ovenbird a RFC 9457', () => {
    it('traduce rate limit (429) y auth error (502 sin secretos) a application/problem+json', async () => {
      ovenbirdMock.pairing.createCode.mockRejectedValueOnce(
        new OvenbirdRateLimitError(429, 'rate_limited', 'Slow down', 2000),
      );
      const rateLimited = await api()
        .post('/api/v1/pairing-codes')
        .set('Authorization', ana.auth)
        .send({})
        .expect(429);
      expect(rateLimited.headers['content-type']).toContain(
        'application/problem+json',
      );
      expect(rateLimited.body.code).toBe('RATE_LIMIT_EXCEEDED');

      ovenbirdMock.pairing.createCode.mockRejectedValueOnce(
        new OvenbirdAuthError(401, 'invalid_client', 'secret-leak-test'),
      );
      const authFailed = await api()
        .post('/api/v1/pairing-codes')
        .set('Authorization', ana.auth)
        .send({})
        .expect(502);
      expect(authFailed.body.code).toBe('UPSTREAM_ERROR');
      expect(authFailed.body.detail).not.toContain('secret-leak-test');
    });
  });

  describe('sin token', () => {
    it.each([
      ['POST', 'post', '/api/v1/pairing-codes'],
      ['GET', 'get', '/api/v1/devices'],
      ['PUT', 'put', '/api/v1/pets/abc/device'],
      ['DELETE', 'delete', '/api/v1/pets/abc/device'],
      ['POST', 'post', '/api/v1/embed-token'],
      ['POST', 'post', '/api/v1/pets/abc/find-me'],
      ['GET', 'get', '/api/v1/pets/abc/commands/cmd-1'],
    ] as const)('%s %s responde 401 UNAUTHORIZED', async (_n, method, path) => {
      const response = await api()[method](path).expect(401);
      expect(response.headers['content-type']).toContain(
        'application/problem+json',
      );
      expect(response.body.code).toBe('UNAUTHORIZED');
    });
  });
});
