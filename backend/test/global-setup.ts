import { execSync } from 'node:child_process';
import type { TestProject } from 'vitest/node';

/** Antes de los e2e: aplica las migraciones en la base de tests. */
export default function setup(project: TestProject): void {
  const databaseUrl = project.config.env.DATABASE_URL;
  try {
    execSync('npx prisma migrate deploy', {
      env: { ...process.env, DATABASE_URL: databaseUrl },
      stdio: 'pipe',
    });
  } catch (error) {
    throw new Error(
      'No se pudo preparar la base de datos de tests. ¿Está levantado Docker? Corré: docker compose up -d',
      { cause: error },
    );
  }
}
