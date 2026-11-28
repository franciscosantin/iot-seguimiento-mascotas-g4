import { Module } from '@nestjs/common';
import { ConfigService } from '@nestjs/config';
import { OvenbirdModule } from '@ovenbird/node/nest';
import type { EnvironmentVariables } from '../common/config/env.validation.js';

/**
 * Registra `OvenbirdModule` de forma global leyendo las credenciales de entorno.
 * Ninguna credencial se expone en logs ni respuestas HTTP.
 */
@Module({
  imports: [
    OvenbirdModule.forRootAsync({
      inject: [ConfigService],
      useFactory: (config: ConfigService<EnvironmentVariables, true>) => ({
        baseUrl: config.get('OVENBIRD_URL', { infer: true }),
        clientId: config.get('OVENBIRD_CLIENT_ID', { infer: true }),
        clientSecret: config.get('OVENBIRD_CLIENT_SECRET', { infer: true }),
      }),
    }),
  ],
  exports: [OvenbirdModule],
})
export class OvenbirdIntegrationModule {}
