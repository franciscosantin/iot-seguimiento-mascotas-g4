import { HttpStatus, Logger } from '@nestjs/common';
import { jest } from '@jest/globals';
import {
  OvenbirdAuthError,
  OvenbirdError,
  OvenbirdNotFoundError,
  OvenbirdRateLimitError,
  OvenbirdValidationError,
} from '@ovenbird/node';
import { AppProblemException } from '../common/errors/app-problem.exception.js';
import {
  callOvenbird,
  translateOvenbirdError,
} from './ovenbird-error.translator.js';

describe('translateOvenbirdError', () => {
  beforeEach(() => {
    jest.spyOn(Logger.prototype, 'error').mockImplementation(() => undefined);
  });

  afterEach(() => {
    jest.restoreAllMocks();
  });

  it('traduce OvenbirdNotFoundError a 404', () => {
    const translated = translateOvenbirdError(
      new OvenbirdNotFoundError(404, 'not_found', 'Device missing'),
      { notFoundCode: 'DEVICE_NOT_FOUND', notFoundDetail: 'Device not found' },
    );

    expect(translated).toBeInstanceOf(AppProblemException);
    expect(translated.getStatus()).toBe(HttpStatus.NOT_FOUND);
    expect(translated.code).toBe('DEVICE_NOT_FOUND');
    expect(translated.detail).toBe('Device not found');
  });

  it('traduce OvenbirdValidationError a 422', () => {
    const translated = translateOvenbirdError(
      new OvenbirdValidationError(422, 'invalid_dp', 'Invalid data point'),
    );

    expect(translated.getStatus()).toBe(HttpStatus.UNPROCESSABLE_ENTITY);
    expect(translated.code).toBe('UNPROCESSABLE_ENTITY');
    expect(translated.detail).toBe('Invalid data point');
  });

  it('traduce OvenbirdRateLimitError a 429', () => {
    const translated = translateOvenbirdError(
      new OvenbirdRateLimitError(429, 'rate_limited', 'Too fast', 5000),
    );

    expect(translated.getStatus()).toBe(HttpStatus.TOO_MANY_REQUESTS);
    expect(translated.code).toBe('RATE_LIMIT_EXCEEDED');
  });

  it('traduce OvenbirdAuthError a 502 con mensaje genérico sin filtrar credenciales', () => {
    const translated = translateOvenbirdError(
      new OvenbirdAuthError(401, 'invalid_client', 'secret xyz rejected'),
    );

    expect(translated.getStatus()).toBe(HttpStatus.BAD_GATEWAY);
    expect(translated.code).toBe('UPSTREAM_ERROR');
    expect(translated.detail).not.toContain('xyz');
  });

  it('traduce errores 5xx y de red (status 0) a 503', () => {
    const serverError = translateOvenbirdError(
      new OvenbirdError(500, 'internal', 'db crash in ovenbird'),
    );
    const networkError = translateOvenbirdError(
      new OvenbirdError(0, 'network_error', 'ECONNREFUSED 10.0.0.1'),
    );

    expect(serverError.getStatus()).toBe(HttpStatus.SERVICE_UNAVAILABLE);
    expect(serverError.detail).not.toContain('db crash');
    expect(networkError.getStatus()).toBe(HttpStatus.SERVICE_UNAVAILABLE);
    expect(networkError.detail).not.toContain('10.0.0.1');
  });

  it('reconoce errores Ovenbird provenientes de un bundle separado (@ovenbird/node/nest)', () => {
    const foreignNotFound = Object.assign(new Error('not found'), {
      name: 'OvenbirdNotFoundError',
      status: 404,
      code: 'not_found',
    });

    const translated = translateOvenbirdError(foreignNotFound, {
      notFoundCode: 'COMMAND_NOT_FOUND',
    });

    expect(translated.getStatus()).toBe(HttpStatus.NOT_FOUND);
    expect(translated.code).toBe('COMMAND_NOT_FOUND');
  });

  it('traduce errores inesperados a 503 sin exponer detalles', () => {
    const translated = translateOvenbirdError(new TypeError('fetch failed'));

    expect(translated.getStatus()).toBe(HttpStatus.SERVICE_UNAVAILABLE);
    expect(translated.code).toBe('UPSTREAM_UNAVAILABLE');
    expect(translated.detail).not.toContain('fetch failed');
  });

  it('callOvenbird devuelve el resultado cuando no falla y traduce cuando rechaza', async () => {
    await expect(callOvenbird(() => Promise.resolve('ok'))).resolves.toBe('ok');

    await expect(
      callOvenbird(() =>
        Promise.reject(new OvenbirdRateLimitError(429, 'rate', 'slow', 1000)),
      ),
    ).rejects.toMatchObject({
      code: 'RATE_LIMIT_EXCEEDED',
    });
  });
});
