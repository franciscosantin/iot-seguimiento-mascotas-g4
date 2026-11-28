import { Module } from '@nestjs/common';
import { ConfigModule } from '@nestjs/config';
import { AuthModule } from './auth/auth.module.js';
import { CapabilitiesModule } from './capabilities/capabilities.module.js';
import { validateEnv } from './common/config/env.validation.js';
import { PrismaModule } from './database/prisma.module.js';
import { DevicesModule } from './devices/devices.module.js';
import { EmbedModule } from './embed/embed.module.js';
import { FindMeModule } from './find-me/find-me.module.js';
import { OvenbirdIntegrationModule } from './ovenbird/ovenbird-integration.module.js';
import { PetsModule } from './pets/pets.module.js';

@Module({
  imports: [
    ConfigModule.forRoot({ isGlobal: true, validate: validateEnv }),
    PrismaModule,
    OvenbirdIntegrationModule,
    CapabilitiesModule,
    AuthModule,
    PetsModule,
    DevicesModule,
    EmbedModule,
    FindMeModule,
  ],
})
export class AppModule {}
