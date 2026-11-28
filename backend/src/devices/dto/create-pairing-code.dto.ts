import { ApiPropertyOptional } from '@nestjs/swagger';
import { IsOptional, IsString, MaxLength } from 'class-validator';

export class CreatePairingCodeDto {
  @ApiPropertyOptional({
    example: 'Collar de Firulais',
    description: 'Etiqueta opcional para identificar la unidad al emparejar',
  })
  @IsOptional()
  @IsString()
  @MaxLength(100)
  label?: string;
}
