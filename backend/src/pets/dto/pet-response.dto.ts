import { ApiProperty } from '@nestjs/swagger';
import type { PetEntity } from '../pet.entity.js';

/** Modelo `Pet` del contrato de interoperabilidad. */
export class PetResponseDto {
  @ApiProperty()
  id: string;

  @ApiProperty()
  name: string;

  @ApiProperty({ example: 'dog', description: '"dog" | "cat" | "other"' })
  species: string;

  @ApiProperty({ type: String, nullable: true })
  breed: string | null;

  @ApiProperty({ type: String, nullable: true, example: '2021-03-04' })
  birthDate: string | null;

  @ApiProperty({ type: String, nullable: true })
  photoUrl: string | null;

  @ApiProperty({
    type: String,
    nullable: true,
    description: 'ID del dispositivo en Ovenbird, o null si no tiene collar',
  })
  deviceId: string | null;

  @ApiProperty({ example: '2026-11-23T14:31:09.000Z' })
  createdAt: string;

  @ApiProperty({ example: '2026-11-23T14:31:09.000Z' })
  updatedAt: string;
}

export function toPetResponse(pet: PetEntity): PetResponseDto {
  return {
    id: pet.id,
    name: pet.name,
    species: pet.species,
    breed: pet.breed,
    birthDate: pet.birthDate?.toISOString().slice(0, 10) ?? null,
    photoUrl: pet.photoUrl,
    deviceId: pet.deviceId,
    createdAt: pet.createdAt.toISOString(),
    updatedAt: pet.updatedAt.toISOString(),
  };
}
