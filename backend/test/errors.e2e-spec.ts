import {
  Body,
  Controller,
  Get,
  type INestApplication,
  Post,
  Query,
  ServiceUnavailableException,
} from '@nestjs/common';
import { Type } from 'class-transformer';
import {
  IsNotEmpty,
  IsOptional,
  IsString,
  ValidateNested,
} from 'class-validator';
import request from 'supertest';
import type { App } from 'supertest/types.js';
import { AppModule } from '../src/app.module.js';
import { AppProblemException } from '../src/common/errors/app-problem.exception.js';
import { paginated } from '../src/common/pagination/paginated.js';
import { PaginationQueryDto } from '../src/common/pagination/pagination-query.dto.js';
import { createTestApp } from './helpers/create-test-app.js';

class ProbeChildDto {
  @IsString()
  label: string;
}

class ProbeDto {
  @IsString()
  @IsNotEmpty()
  name: string;

  @IsOptional()
  @ValidateNested()
  @Type(() => ProbeChildDto)
  child?: ProbeChildDto;
}

// Controlador solo de prueba: ejercita el ValidationPipe y el filtro reales.
@Controller('probe')
class ProbeController {
  @Post()
  create(@Body() dto: ProbeDto) {
    return dto;
  }

  @Get('problem')
  problem() {
    throw new AppProblemException(409, 'PROBE_CONFLICT', 'Probe conflict');
  }

  @Get('boom')
  boom() {
    throw new Error('secreto interno');
  }

  @Get('unavailable')
  unavailable() {
    throw new ServiceUnavailableException('Upstream service unavailable');
  }

  @Get('page')
  page(@Query() query: PaginationQueryDto) {
    return paginated([], query, 0);
  }
}

describe('Errores RFC 9457, validación y paginación', () => {
  let app: INestApplication<App>;

  beforeAll(async () => {
    app = await createTestApp({
      imports: [AppModule],
      controllers: [ProbeController],
    });
    app.useLogger(false);
  });

  afterAll(async () => {
    await app.close();
  });

  const api = () => request(app.getHttpServer());

  describe('formato de error', () => {
    it('ruta inexistente → 404 problem+json con code NOT_FOUND', async () => {
      const response = await api().get('/api/v1/no-existe').expect(404);

      expect(response.headers['content-type']).toContain(
        'application/problem+json',
      );
      expect(response.body).toMatchObject({
        type: 'about:blank',
        title: 'Not Found',
        status: 404,
        code: 'NOT_FOUND',
      });
      expect(typeof response.body.detail).toBe('string');
    });

    it('AppProblemException → status, code y detail indicados', async () => {
      const response = await api().get('/api/v1/probe/problem').expect(409);

      expect(response.headers['content-type']).toContain(
        'application/problem+json',
      );
      expect(response.body).toEqual({
        type: 'about:blank',
        title: 'Conflict',
        status: 409,
        detail: 'Probe conflict',
        code: 'PROBE_CONFLICT',
      });
    });

    it('error inesperado → 500 genérico sin filtrar el mensaje interno', async () => {
      const response = await api().get('/api/v1/probe/boom').expect(500);

      expect(response.headers['content-type']).toContain(
        'application/problem+json',
      );
      expect(response.body.code).toBe('INTERNAL_SERVER_ERROR');
      expect(JSON.stringify(response.body)).not.toContain('secreto');
    });

    it('excepción HTTP 5xx de Nest → conserva su status (no se convierte en 500)', async () => {
      const response = await api().get('/api/v1/probe/unavailable').expect(503);

      expect(response.headers['content-type']).toContain(
        'application/problem+json',
      );
      expect(response.body).toEqual({
        type: 'about:blank',
        title: 'Service Unavailable',
        status: 503,
        detail: 'Upstream service unavailable',
        code: 'SERVICE_UNAVAILABLE',
      });
    });

    it('JSON mal formado → 400 en formato problem', async () => {
      const response = await api()
        .post('/api/v1/probe')
        .set('content-type', 'application/json')
        .send('{"name": ')
        .expect(400);

      expect(response.headers['content-type']).toContain(
        'application/problem+json',
      );
      expect(response.body.code).toBe('BAD_REQUEST');
    });
  });

  describe('validación de DTO', () => {
    it('DTO inválido → 400 VALIDATION_ERROR con errors[{ field, message }]', async () => {
      const response = await api()
        .post('/api/v1/probe')
        .send({ name: '', child: { label: 5 } })
        .expect(400);

      expect(response.body).toMatchObject({
        status: 400,
        code: 'VALIDATION_ERROR',
      });
      const fields = response.body.errors.map(
        (error: { field: string }) => error.field,
      );
      expect(fields).toEqual(expect.arrayContaining(['name', 'child.label']));
      expect(typeof response.body.errors[0].message).toBe('string');
    });

    it('ignora los campos extra sin rechazar el pedido', async () => {
      const response = await api()
        .post('/api/v1/probe')
        .send({ name: 'ok', extra: 'de otro grupo' })
        .expect(201);

      expect(response.body).toEqual({ name: 'ok' });
    });
  });

  describe('paginación', () => {
    it('usa page 1 y limit 20 por defecto', async () => {
      const response = await api().get('/api/v1/probe/page').expect(200);

      expect(response.body).toEqual({
        data: [],
        meta: { page: 1, limit: 20, total: 0 },
      });
    });

    it('convierte page y limit a número', async () => {
      const response = await api()
        .get('/api/v1/probe/page?page=3&limit=100')
        .expect(200);

      expect(response.body.meta).toEqual({ page: 3, limit: 100, total: 0 });
    });

    it.each(['page=0', 'limit=0', 'limit=101', 'limit=abc'])(
      '%s → 400 VALIDATION_ERROR',
      async (query) => {
        const response = await api()
          .get(`/api/v1/probe/page?${query}`)
          .expect(400);

        expect(response.body.code).toBe('VALIDATION_ERROR');
      },
    );
  });
});
