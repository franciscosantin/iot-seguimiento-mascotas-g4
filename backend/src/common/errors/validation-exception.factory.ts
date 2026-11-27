import { HttpStatus, type ValidationError } from '@nestjs/common';
import {
  AppProblemException,
  type ProblemFieldError,
} from './app-problem.exception.js';

function toFieldErrors(
  errors: ValidationError[],
  parent = '',
): ProblemFieldError[] {
  return errors.flatMap((error) => {
    const field = parent ? `${parent}.${error.property}` : error.property;
    const own = Object.values(error.constraints ?? {}).map((message) => ({
      field,
      message,
    }));
    return [...own, ...toFieldErrors(error.children ?? [], field)];
  });
}

/** `exceptionFactory` del ValidationPipe: errores de DTO → `errors: [{ field, message }]`. */
export function validationExceptionFactory(
  errors: ValidationError[],
): AppProblemException {
  return new AppProblemException(
    HttpStatus.BAD_REQUEST,
    'VALIDATION_ERROR',
    'Request validation failed',
    toFieldErrors(errors),
  );
}
