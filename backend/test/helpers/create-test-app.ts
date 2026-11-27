import type { INestApplication, ModuleMetadata } from '@nestjs/common';
import { ConfigService } from '@nestjs/config';
import { Test } from '@nestjs/testing';
import type { App } from 'supertest/types.js';
import { AppModule } from '../../src/app.module.js';
import { setupApp } from '../../src/common/setup-app.js';
import { PrismaService } from '../../src/database/prisma.service.js';

/** Levanta la app con la misma configuración HTTP que `main.ts`. */
export async function createTestApp(
  metadata: ModuleMetadata = { imports: [AppModule] },
): Promise<INestApplication<App>> {
  const moduleRef = await Test.createTestingModule(metadata).compile();
  const app = moduleRef.createNestApplication<INestApplication<App>>();
  setupApp(app);
  await app.init();
  return app;
}

/** Vacía la base de tests: al borrar los usuarios, el resto cae en cascada. */
export async function resetDatabase(app: INestApplication): Promise<void> {
  // Resguardo: jamás borrar los datos de la base de desarrollo.
  const url = app.get(ConfigService).getOrThrow<string>('DATABASE_URL');
  if (!url.endsWith('/pets_test')) {
    throw new Error('resetDatabase solo puede usarse con la base de tests');
  }
  await app.get(PrismaService).user.deleteMany();
}
