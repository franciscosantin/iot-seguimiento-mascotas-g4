import { Module } from '@nestjs/common';
import { PetsRepository } from './pets.repository.js';
import { PetsService } from './pets.service.js';

// El repositorio no se exporta: otros módulos acceden a las mascotas por PetsService.
@Module({ providers: [PetsService, PetsRepository], exports: [PetsService] })
export class PetsModule {}
