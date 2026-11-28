import {
  type ArgumentsHost,
  Catch,
  type ExceptionFilter,
  HttpException,
  HttpStatus,
  Logger,
} from '@nestjs/common';
import type { Response } from 'express';
import {
  AppProblemException,
  type ProblemFieldError,
} from './app-problem.exception.js';

interface Problem {
  type: string;
  title: string;
  status: number;
  detail: string;
  code: string;
  errors?: ProblemFieldError[];
}

/** Nombre del estado HTTP en UPPER_SNAKE_CASE, p. ej. 404 → NOT_FOUND. */
function statusName(status: number): string {
  return HttpStatus[status] ?? 'ERROR';
}

function titleFor(status: number): string {
  return statusName(status)
    .split('_')
    .map((word) => word.charAt(0) + word.slice(1).toLowerCase())
    .join(' ');
}

/** Filtro global: toda respuesta de error sale como `application/problem+json` (RFC 9457). */
@Catch()
export class ProblemDetailsFilter implements ExceptionFilter {
  private readonly logger = new Logger(ProblemDetailsFilter.name);

  catch(exception: unknown, host: ArgumentsHost): void {
    const response = host.switchToHttp().getResponse<Response>();
    const problem = this.toProblem(exception);
    response
      .status(problem.status)
      .type('application/problem+json')
      .json(problem);
  }

  private toProblem(exception: unknown): Problem {
    if (exception instanceof AppProblemException) {
      const status = exception.getStatus();
      return {
        type: 'about:blank',
        title: titleFor(status),
        status,
        detail: exception.detail,
        code: exception.code,
        ...(exception.errors && { errors: exception.errors }),
      };
    }

    if (exception instanceof HttpException) {
      const status = exception.getStatus();
      if (status >= HttpStatus.INTERNAL_SERVER_ERROR) {
        this.logger.error(exception.stack);
      }
      return {
        type: 'about:blank',
        title: titleFor(status),
        status,
        detail: exception.message,
        code: statusName(status),
      };
    }

    // Error inesperado: el detalle queda solo en el log, nunca en la respuesta.
    this.logger.error(
      exception instanceof Error ? exception.stack : String(exception),
    );
    const status = HttpStatus.INTERNAL_SERVER_ERROR;
    return {
      type: 'about:blank',
      title: titleFor(status),
      status,
      detail: 'An unexpected error occurred',
      code: statusName(status),
    };
  }
}
