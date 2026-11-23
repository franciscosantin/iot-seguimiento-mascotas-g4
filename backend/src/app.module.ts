import { Module } from '@nestjs/common';
import { ConfigModule } from '@nestjs/config';
import { CapabilitiesModule } from './capabilities/capabilities.module.js';
import { validateEnv } from './common/config/env.validation.js';

@Module({
  imports: [
    ConfigModule.forRoot({ isGlobal: true, validate: validateEnv }),
    CapabilitiesModule,
  ],
})
export class AppModule {}
