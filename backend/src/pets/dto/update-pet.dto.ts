import { PartialType } from '@nestjs/swagger';
import { CreatePetDto } from './create-pet.dto.js';

/** Mismos campos y validaciones que al crear, todos opcionales. */
export class UpdatePetDto extends PartialType(CreatePetDto) {}
