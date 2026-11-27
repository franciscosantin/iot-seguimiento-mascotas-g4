import { validationExceptionFactory } from './validation-exception.factory.js';

describe('validationExceptionFactory', () => {
  it('devuelve un 400 VALIDATION_ERROR', () => {
    const exception = validationExceptionFactory([]);

    expect(exception.getStatus()).toBe(400);
    expect(exception.code).toBe('VALIDATION_ERROR');
  });

  it('genera un error por cada mensaje de cada campo', () => {
    const exception = validationExceptionFactory([
      {
        property: 'password',
        constraints: { minLength: 'too short', isString: 'must be a string' },
      },
      { property: 'email', constraints: { isEmail: 'must be an email' } },
    ]);

    expect(exception.errors).toEqual([
      { field: 'password', message: 'too short' },
      { field: 'password', message: 'must be a string' },
      { field: 'email', message: 'must be an email' },
    ]);
  });

  it('informa los campos anidados como padre.hijo', () => {
    const exception = validationExceptionFactory([
      {
        property: 'child',
        children: [
          { property: 'label', constraints: { isString: 'must be a string' } },
        ],
      },
    ]);

    expect(exception.errors).toEqual([
      { field: 'child.label', message: 'must be a string' },
    ]);
  });
});
