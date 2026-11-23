import { validateEnv } from './env.validation.js';

const valid = { DATABASE_URL: 'postgresql://user:pass@localhost:5432/db' };

describe('validateEnv', () => {
  describe('PORT', () => {
    it('usa 3001 cuando no está definido', () => {
      expect(validateEnv(valid).PORT).toBe(3001);
    });

    it('lo convierte a número', () => {
      expect(validateEnv({ ...valid, PORT: '4000' }).PORT).toBe(4000);
    });

    it('rechaza un valor no numérico nombrando la variable', () => {
      expect(() => validateEnv({ ...valid, PORT: 'abc' })).toThrow(/PORT/);
    });

    it('rechaza un valor fuera de rango', () => {
      expect(() => validateEnv({ ...valid, PORT: '70000' })).toThrow(/PORT/);
    });
  });

  describe('DATABASE_URL', () => {
    it('es obligatoria', () => {
      expect(() => validateEnv({})).toThrow(/DATABASE_URL/);
    });

    it('tiene que ser una URL de PostgreSQL', () => {
      expect(() => validateEnv({ DATABASE_URL: 'mysql://x' })).toThrow(
        /DATABASE_URL/,
      );
    });

    it('acepta una URL postgresql://', () => {
      expect(validateEnv(valid).DATABASE_URL).toBe(valid.DATABASE_URL);
    });
  });
});
