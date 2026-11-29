import { HttpStatus, Logger } from '@nestjs/common';
import {
  OvenbirdAuthError,
  OvenbirdError,
  OvenbirdNotFoundError,
  OvenbirdRateLimitError,
  OvenbirdValidationError,
} from '@ovenbird/node';
import { AppProblemException } from '../common/errors/app-problem.exception.js';

const logger = new Logger('OvenbirdErrorTranslator');

export interface OvenbirdErrorOptions {
  notFoundCode?: string;
  notFoundDetail?: string;
}

interface OvenbirdLikeError extends Error {
  status: number;
  code: string;
}

/**
 * `@ovenbird/node/nest` empaqueta sus propias clases de error separadas de
 * `@ovenbird/node`, por lo que `instanceof` solo no alcanza en runtime.
 */
function isOvenbirdLikeError(error: unknown): error is OvenbirdLikeError {
  if (error instanceof OvenbirdError) return true;
  if (!(error instanceof Error)) return false;
  const candidate = error as Partial<OvenbirdLikeError>;
  return (
    typeof candidate.status === 'number' &&
    typeof candidate.code === 'string' &&
    error.name.startsWith('Ovenbird')
  );
}

/**
 * Traduce errores de `@ovenbird/node` (y fallas de red) a `AppProblemException` (RFC 9457)
 * sin exponer credenciales ni detalles internos de la plataforma.
 */
export function translateOvenbirdError(
  error: unknown,
  options: OvenbirdErrorOptions = {},
): AppProblemException {
  if (error instanceof AppProblemException) {
    return error;
  }

  if (isOvenbirdLikeError(error)) {
    if (
      error instanceof OvenbirdNotFoundError ||
      error.name === 'OvenbirdNotFoundError' ||
      error.status === 404
    ) {
      return new AppProblemException(
        HttpStatus.NOT_FOUND,
        options.notFoundCode ?? 'NOT_FOUND',
        options.notFoundDetail ?? 'Resource not found in IoT platform',
      );
    }

    if (
      error instanceof OvenbirdValidationError ||
      error.name === 'OvenbirdValidationError' ||
      error.status === 422
    ) {
      return new AppProblemException(
        HttpStatus.UNPROCESSABLE_ENTITY,
        'UNPROCESSABLE_ENTITY',
        error.message || 'Invalid parameters for IoT platform',
      );
    }

    if (
      error instanceof OvenbirdRateLimitError ||
      error.name === 'OvenbirdRateLimitError' ||
      error.status === 429
    ) {
      return new AppProblemException(
        HttpStatus.TOO_MANY_REQUESTS,
        'RATE_LIMIT_EXCEEDED',
        'IoT platform rate limit exceeded, please retry later',
      );
    }

    if (
      error instanceof OvenbirdAuthError ||
      error.name === 'OvenbirdAuthError' ||
      error.status === 401 ||
      error.status === 403
    ) {
      logger.error(
        `Ovenbird authentication error (status=${error.status}, code=${error.code})`,
      );
      return new AppProblemException(
        HttpStatus.BAD_GATEWAY,
        'UPSTREAM_ERROR',
        'IoT platform communication error',
      );
    }

    if (error.status === 0 || error.status >= 500) {
      logger.error(
        `Ovenbird unavailable (status=${error.status}, code=${error.code})`,
      );
      return new AppProblemException(
        HttpStatus.SERVICE_UNAVAILABLE,
        'UPSTREAM_UNAVAILABLE',
        'IoT platform is temporarily unavailable',
      );
    }

    logger.error(
      `Unexpected Ovenbird error (status=${error.status}, code=${error.code})`,
    );
    return new AppProblemException(
      HttpStatus.BAD_GATEWAY,
      'UPSTREAM_ERROR',
      'IoT platform communication error',
    );
  }

  logger.error(
    `Unexpected error calling Ovenbird (${error instanceof Error ? error.name : 'unknown'})`,
  );
  return new AppProblemException(
    HttpStatus.SERVICE_UNAVAILABLE,
    'UPSTREAM_UNAVAILABLE',
    'IoT platform is temporarily unavailable',
  );
}

/** Ejecuta una llamada al SDK de Ovenbird traduciendo sus errores a RFC 9457. */
export async function callOvenbird<T>(
  operation: () => Promise<T>,
  options: OvenbirdErrorOptions = {},
): Promise<T> {
  try {
    return await operation();
  } catch (error) {
    throw translateOvenbirdError(error, options);
  }
}
