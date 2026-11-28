// Pruebas de punta a punta (`npm run test:e2e`), contra PostgreSQL real.
import base from './jest.config.js';

// Variables de entorno de los e2e: valores locales de prueba (servicio `db-test`
// de docker-compose.yml), no secretos. Tienen prioridad sobre las de `.env`,
// así los tests nunca usan la base de desarrollo.
Object.assign(process.env, {
  DATABASE_URL: 'postgresql://pets:pets@localhost:5433/pets_test',
  JWT_SECRET: 'e2e-only-secret-not-used-outside-tests',
  JWT_EXPIRES_IN: '3600',
  OVENBIRD_URL: 'http://ovenbird.test',
  OVENBIRD_CLIENT_ID: 'e2e-client-id',
  OVENBIRD_CLIENT_SECRET: 'e2e-client-secret',
  FIND_ME_TTL_S: '330',
});

/** @type {import('jest').Config} */
export default {
  ...base,
  testRegex: '/test/.*\\.e2e-spec\\.ts$',
  // Aplica las migraciones en la base de tests antes de empezar.
  globalSetup: '<rootDir>/test/global-setup.ts',
  // La base es real y compartida: los archivos corren de a uno.
  maxWorkers: 1,
};
