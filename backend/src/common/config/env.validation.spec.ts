import { validateEnv } from './env.validation.js';

describe('validateEnv', () => {
  it('usa 3001 cuando PORT no está definido', () => {
    expect(validateEnv({}).PORT).toBe(3001);
  });

  it('convierte PORT a número', () => {
    expect(validateEnv({ PORT: '4000' }).PORT).toBe(4000);
  });

  it('rechaza un PORT no numérico nombrando la variable', () => {
    expect(() => validateEnv({ PORT: 'abc' })).toThrow(/PORT/);
  });

  it('rechaza un PORT fuera de rango', () => {
    expect(() => validateEnv({ PORT: '70000' })).toThrow(/PORT/);
  });
});
