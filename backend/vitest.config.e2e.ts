import { defineConfig } from 'vitest/config';

export default defineConfig({
  resolve: { tsconfigPaths: true },
  test: {
    globals: true,
    root: './',
    include: ['**/*.e2e-spec.ts'],
    // Los e2e usan una base real y compartida: los archivos corren de a uno.
    fileParallelism: false,
    globalSetup: './test/global-setup.ts',
    // Valores locales de prueba (servicio `db-test` de docker-compose.yml). No son secretos.
    env: {
      DATABASE_URL: 'postgresql://pets:pets@localhost:5433/pets_test',
      JWT_SECRET: 'e2e-only-secret-not-used-outside-tests',
      JWT_EXPIRES_IN: '3600',
    },
  },
});
