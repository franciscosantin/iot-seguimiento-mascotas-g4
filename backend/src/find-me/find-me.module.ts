import { Module } from '@nestjs/common';
import { PetsModule } from '../pets/pets.module.js';
import { FindMeController } from './find-me.controller.js';
import { FindMeRepository } from './find-me.repository.js';
import { FindMeService } from './find-me.service.js';

@Module({
  imports: [PetsModule],
  controllers: [FindMeController],
  providers: [FindMeService, FindMeRepository],
})
export class FindMeModule {}
