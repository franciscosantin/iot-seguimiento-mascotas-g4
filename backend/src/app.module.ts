import { Module } from '@nestjs/common';
import { ConfigModule } from '@nestjs/config';
import { CapabilitiesModule } from './capabilities/capabilities.module.js';
import { validateEnv } from './common/config/env.validation.js';
import { PrismaModule } from './database/prisma.module.js';

@Module({
  imports: [
    ConfigModule.forRoot({ isGlobal: true, validate: validateEnv }),
    PrismaModule,
    CapabilitiesModule,
  ],
})
export class AppModule {}
