import { type INestApplication, ValidationPipe } from '@nestjs/common';
import { DocumentBuilder, SwaggerModule } from '@nestjs/swagger';
import { ProblemDetailsFilter } from './errors/problem-details.filter.js';
import { validationExceptionFactory } from './errors/validation-exception.factory.js';

/** Configuración HTTP común a `main.ts` y a los tests e2e. */
export function setupApp(app: INestApplication): void {
  app.setGlobalPrefix('api/v1');
  app.enableCors();
  app.useGlobalPipes(
    new ValidationPipe({
      whitelist: true,
      forbidNonWhitelisted: false,
      transform: true,
      exceptionFactory: validationExceptionFactory,
    }),
  );
  app.useGlobalFilters(new ProblemDetailsFilter());

  const config = new DocumentBuilder()
    .setTitle('Seguimiento de mascotas — Grupo 4')
    .setDescription('API REST del backend (Interfaz 2, variante find-and-guide)')
    .setVersion('1')
    .addBearerAuth()
    .build();
  // UI en /api/docs y JSON en /api/docs-json (fuera del prefijo /api/v1).
  SwaggerModule.setup('api/docs', app, () =>
    SwaggerModule.createDocument(app, config),
  );
}
