import { ApiProperty, ApiPropertyOptional } from '@nestjs/swagger';
import {
  IsISO8601,
  IsNotEmpty,
  IsOptional,
  IsString,
  Matches,
} from 'class-validator';

export class CreatePetDto {
  @ApiProperty({ example: 'Michi' })
  @IsString()
  @IsNotEmpty()
  name: string;

  // Texto libre para ser compatible con otros grupos; los valores previstos son estos tres.
  @ApiProperty({ example: 'cat', description: '"dog" | "cat" | "other"' })
  @IsString()
  @IsNotEmpty()
  species: string;

  @ApiPropertyOptional({ type: String, nullable: true })
  @IsOptional()
  @IsString()
  breed?: string | null;

  @ApiPropertyOptional({
    type: String,
    nullable: true,
    example: '2021-03-04',
    description: 'YYYY-MM-DD o fecha y hora ISO 8601; se guarda solo la fecha',
  })
  @IsOptional()
  @IsISO8601({ strict: true })
  @Matches(/^\d{4}-\d{2}-\d{2}/, {
    message: 'birthDate must start with a YYYY-MM-DD date',
  })
  birthDate?: string | null;

  @ApiPropertyOptional({ type: String, nullable: true })
  @IsOptional()
  @IsString()
  photoUrl?: string | null;
}
