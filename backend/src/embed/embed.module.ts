import { Module } from '@nestjs/common';
import { PetsModule } from '../pets/pets.module.js';
import { EmbedController } from './embed.controller.js';
import { EmbedService } from './embed.service.js';

@Module({
  imports: [PetsModule],
  controllers: [EmbedController],
  providers: [EmbedService],
})
export class EmbedModule {}
