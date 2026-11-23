import type { INestApplication, ModuleMetadata } from '@nestjs/common';
import { Test } from '@nestjs/testing';
import type { App } from 'supertest/types.js';
import { AppModule } from '../../src/app.module.js';
import { setupApp } from '../../src/common/setup-app.js';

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
