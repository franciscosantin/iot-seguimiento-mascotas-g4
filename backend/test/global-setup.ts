import { execSync } from 'node:child_process';

/**
 * Antes de los e2e: aplica las migraciones en la base de tests.
 * `DATABASE_URL` ya apunta a esa base (ver jest.config.e2e.js).
 */
export default function globalSetup(): void {
  try {
    execSync('npx prisma migrate deploy', { stdio: 'pipe' });
  } catch (error) {
    throw new Error(
      'No se pudo preparar la base de datos de tests. ¿Está levantado Docker? Corré: docker compose up -d',
      { cause: error },
    );
  }
}
