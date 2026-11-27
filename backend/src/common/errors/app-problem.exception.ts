import { HttpException } from '@nestjs/common';

export interface ProblemFieldError {
  field: string;
  message: string;
}

/** Error de dominio que el filtro global serializa como RFC 9457. */
export class AppProblemException extends HttpException {
  constructor(
    status: number,
    readonly code: string,
    readonly detail: string,
    readonly errors?: ProblemFieldError[],
  ) {
    super(detail, status);
  }
}
