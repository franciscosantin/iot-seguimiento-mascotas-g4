import { validateEnv } from './env.validation.js';

const valid = {
  DATABASE_URL: 'postgresql://user:pass@localhost:5432/db',
  JWT_SECRET: 'a'.repeat(32),
  OVENBIRD_URL: 'https://iotplatform.ovenbirdconsulting.com.ar',
  OVENBIRD_CLIENT_ID: 'test-client-id',
  OVENBIRD_CLIENT_SECRET: 'test-client-secret',
};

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
      expect(() => validateEnv({ ...valid, DATABASE_URL: undefined })).toThrow(
        /DATABASE_URL/,
      );
    });

    it('tiene que ser una URL de PostgreSQL', () => {
      expect(() =>
        validateEnv({ ...valid, DATABASE_URL: 'mysql://x' }),
      ).toThrow(/DATABASE_URL/);
    });

    it('acepta una URL postgresql://', () => {
      expect(validateEnv(valid).DATABASE_URL).toBe(valid.DATABASE_URL);
    });
  });

  describe('JWT_SECRET', () => {
    it('es obligatoria', () => {
      expect(() => validateEnv({ ...valid, JWT_SECRET: undefined })).toThrow(
        /JWT_SECRET/,
      );
    });

    it('rechaza un secreto de menos de 32 caracteres', () => {
      expect(() => validateEnv({ ...valid, JWT_SECRET: 'corto' })).toThrow(
        /JWT_SECRET/,
      );
    });
  });

  describe('JWT_EXPIRES_IN', () => {
    it('usa 3600 segundos cuando no está definido', () => {
      expect(validateEnv(valid).JWT_EXPIRES_IN).toBe(3600);
    });

    it('lo convierte a número', () => {
      expect(
        validateEnv({ ...valid, JWT_EXPIRES_IN: '900' }).JWT_EXPIRES_IN,
      ).toBe(900);
    });

    it('rechaza un valor no numérico', () => {
      expect(() => validateEnv({ ...valid, JWT_EXPIRES_IN: '1h' })).toThrow(
        /JWT_EXPIRES_IN/,
      );
    });
  });

  describe('OVENBIRD_URL', () => {
    it('es obligatoria', () => {
      expect(() => validateEnv({ ...valid, OVENBIRD_URL: undefined })).toThrow(
        /OVENBIRD_URL/,
      );
    });

    it('tiene que ser una URL http(s)://', () => {
      expect(() =>
        validateEnv({ ...valid, OVENBIRD_URL: 'ftp://example.com' }),
      ).toThrow(/OVENBIRD_URL/);
    });
  });

  describe('OVENBIRD_CLIENT_ID y OVENBIRD_CLIENT_SECRET', () => {
    it('rechaza OVENBIRD_CLIENT_ID ausente o vacío', () => {
      expect(() => validateEnv({ ...valid, OVENBIRD_CLIENT_ID: '' })).toThrow(
        /OVENBIRD_CLIENT_ID/,
      );
    });

    it('rechaza OVENBIRD_CLIENT_SECRET ausente o vacío', () => {
      expect(() =>
        validateEnv({ ...valid, OVENBIRD_CLIENT_SECRET: '' }),
      ).toThrow(/OVENBIRD_CLIENT_SECRET/);
    });
  });

  describe('FIND_ME_TTL_S', () => {
    it('usa 330 segundos cuando no está definido', () => {
      expect(validateEnv(valid).FIND_ME_TTL_S).toBe(330);
    });

    it('lo convierte a número', () => {
      expect(
        validateEnv({ ...valid, FIND_ME_TTL_S: '120' }).FIND_ME_TTL_S,
      ).toBe(120);
    });

    it('rechaza valores fuera de rango', () => {
      expect(() => validateEnv({ ...valid, FIND_ME_TTL_S: '0' })).toThrow(
        /FIND_ME_TTL_S/,
      );
      expect(() => validateEnv({ ...valid, FIND_ME_TTL_S: '4000' })).toThrow(
        /FIND_ME_TTL_S/,
      );
    });
  });
});
